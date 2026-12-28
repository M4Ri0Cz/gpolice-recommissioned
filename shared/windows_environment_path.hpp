#pragma once
#ifdef _WIN32
#include "readonly_file.h"
#include <optional>
#include <stdexcept>
namespace gp::host {
inline std::optional<std::filesystem::path> environment_path(const wchar_t* name) {
    DWORD n=GetEnvironmentVariableW(name,nullptr,0);
    if(!n)return std::nullopt;
    if(n>32768)throw std::runtime_error("Host environment path too long");
    std::wstring text(n,L'\0');DWORD read=GetEnvironmentVariableW(name,text.data(),n);
    if(!read || read>=n)throw std::runtime_error("Host environment path changed while reading");
    text.resize(read);return std::filesystem::path(text);
}
}
#endif
