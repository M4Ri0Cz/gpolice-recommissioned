#pragma once
// Windows host files, not guest paths. GP1's rooted config transaction is separate.
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../../../../shared/windows_environment_path.hpp"
#include <filesystem>
#include <algorithm>
#include <atomic>
#include <optional>
#include <stdexcept>
#include <system_error>
#include <string_view>
namespace gp::host {
inline void win_error(const char* operation) {
    throw std::system_error(int(GetLastError()),std::system_category(),operation);
}
struct Handle {
    HANDLE value=INVALID_HANDLE_VALUE;
    Handle()=default;
    explicit Handle(HANDLE h):value(h){}
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
    ~Handle(){if(value && value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
};
// Fault callback is passed by tests explicitly; production never reads a fault env.
using WriteProbe=void(*)(const char*,size_t);
inline bool atomic_write(const std::filesystem::path& target,std::string_view bytes,
                         bool replace=true,WriteProbe probe=nullptr) {
    if(target.native().find(wchar_t(0))!=target.native().npos)throw std::runtime_error("Embedded NUL in host path");
    static std::atomic<unsigned long> sequence{};
    std::filesystem::path temporary;
    Handle file;
    for(unsigned attempt=0;attempt<128;++attempt) {
        temporary=target.parent_path()/(L"."+target.filename().wstring()+L"."+
            std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(sequence.fetch_add(1))+L".tmp");
        file.value=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file.value!=INVALID_HANDLE_VALUE)break;
        if(GetLastError()!=ERROR_FILE_EXISTS && GetLastError()!=ERROR_ALREADY_EXISTS)win_error("Create atomic sibling");
    }
    if(file.value==INVALID_HANDLE_VALUE)throw std::runtime_error("Atomic sibling collision limit");
    try {
        size_t at=0;
        while(at<bytes.size()) {
            if(probe)probe("write",at);
            DWORD written=0;
            const DWORD count=DWORD((std::min)(size_t(4096),bytes.size()-at));
            if(!WriteFile(file.value,bytes.data()+at,count,&written,nullptr))win_error("Write atomic sibling");
            if(!written)throw std::runtime_error("Zero-length atomic write");
            at+=written;
        }
        if(probe)probe("flush",at);
        if(!FlushFileBuffers(file.value))win_error("Flush atomic sibling");
        HANDLE closed=file.value;file.value=INVALID_HANDLE_VALUE;
        if(!CloseHandle(closed))win_error("Close atomic sibling");
        if(probe)probe("publish",at);
        if(!MoveFileExW(temporary.c_str(),target.c_str(),replace?MOVEFILE_REPLACE_EXISTING:0)) {
            DWORD error=GetLastError();
            if(!replace && (error==ERROR_ALREADY_EXISTS || error==ERROR_FILE_EXISTS)) {
                DeleteFileW(temporary.c_str());return false;
            }
            SetLastError(error);win_error("Publish atomic sibling");
        }
        return true;
    } catch(...) {
        if(file.value!=INVALID_HANDLE_VALUE){CloseHandle(file.value);file.value=INVALID_HANDLE_VALUE;}
        DeleteFileW(temporary.c_str());throw;
    }
}
}
#endif
