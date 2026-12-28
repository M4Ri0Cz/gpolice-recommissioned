#pragma once
#ifdef _WIN32
#include "windows_host_file.hpp"
#include <chrono>
#include <functional>
#include <vector>
namespace gp::host {
inline std::wstring wide(const std::string& utf8) {
    if(utf8.empty())return {};
    wchar_t* p=gp_readonly_wide_path(utf8.c_str());
    if(!p)throw std::runtime_error("Invalid UTF-8 helper argument");
    std::wstring out(p);free(p);return out;
}
inline std::wstring quote(const std::wstring& word) {
    std::wstring out=L"\"";unsigned slashes=0;
    for(auto c:word) {
        if(c==L'\\'){++slashes;continue;}
        out.append(c==L'"'?slashes*2+1:slashes,L'\\');slashes=0;out+=c;
    }
    out.append(slashes*2,L'\\');return out+L'"';
}
inline std::filesystem::path executable_path() {
    std::vector<wchar_t> text(32768);
    DWORD n=GetModuleFileNameW(nullptr,text.data(),DWORD(text.size()));
    if(!n || n>=text.size())win_error("Get native executable path");
    return std::filesystem::path(std::wstring(text.data(),n));
}
inline std::filesystem::path helper_python() {
    // Never search PATH or invoke a shell. Portable runtime staging belongs to S3.
    if(const wchar_t* p=_wgetenv(L"WOJ_PYTHON")) {
        std::filesystem::path path(p);
        if(path.is_absolute() && std::filesystem::is_regular_file(path))return path;
        throw std::runtime_error("WOJ_PYTHON must name an absolute Python executable");
    }
    auto path=executable_path().parent_path()/L"runtime/python.exe";
    if(!std::filesystem::is_regular_file(path))throw std::runtime_error("Missing private Python; set WOJ_PYTHON to its absolute executable path");
    return path;
}
// Callback runs at least every polling iteration, with at most 4 KiB per read.
// Returning false or throwing cancels the entire exclusively owned job.
inline DWORD run_child(const std::filesystem::path& executable,const std::vector<std::string>& args,
    const std::function<void(std::string_view)>& output={},const std::function<bool()>& service={},
    unsigned timeout_ms=600000,size_t max_output=1024*1024) {
    if(executable.native().find(wchar_t(0))!=executable.native().npos)throw std::runtime_error("Embedded NUL in helper executable path");
    if(!executable.is_absolute() || !std::filesystem::is_regular_file(executable))throw std::runtime_error("Helper executable must be an existing absolute path");
    DWORD binary_type=0;
    if(!GetBinaryTypeW(executable.c_str(),&binary_type))win_error("Inspect helper executable");
    if(binary_type!=SCS_32BIT_BINARY && binary_type!=SCS_64BIT_BINARY)throw std::runtime_error("Helper must be a Windows PE executable, not a DOS/script image");
    std::wstring command=quote(executable.wstring());
    for(const auto& arg:args){if(arg.find('\0')!=std::string::npos)throw std::runtime_error("Embedded NUL in helper argument");command+=L' '+quote(wide(arg));}
    if(command.size()>=32767)throw std::runtime_error("Helper command line too long");
    Handle job(CreateJobObjectW(nullptr,nullptr));if(!job.value)win_error("Create helper job");
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if(!SetInformationJobObject(job.value,JobObjectExtendedLimitInformation,&limits,sizeof limits))win_error("Set helper job ownership");
    SECURITY_ATTRIBUTES security{sizeof security,nullptr,TRUE};
    HANDLE rd,wr;
    if(!CreatePipe(&rd,&wr,&security,0))win_error("Create helper stdout pipe");
    Handle input(rd),output_pipe(wr);
    if(!SetHandleInformation(input.value,HANDLE_FLAG_INHERIT,0))win_error("Protect helper read handle");
    Handle null(CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&security,OPEN_EXISTING,0,nullptr));
    if(null.value==INVALID_HANDLE_VALUE)win_error("Open helper null input");
    HANDLE stderr_source=GetStdHandle(STD_ERROR_HANDLE),stderr_copy=nullptr;
    if(stderr_source && stderr_source!=INVALID_HANDLE_VALUE)
        DuplicateHandle(GetCurrentProcess(),stderr_source,GetCurrentProcess(),&stderr_copy,0,TRUE,DUPLICATE_SAME_ACCESS);
    Handle error(stderr_copy?stderr_copy:INVALID_HANDLE_VALUE);
    HANDLE handles[]={output_pipe.value,null.value,stderr_copy?stderr_copy:null.value};
    SIZE_T bytes=0;InitializeProcThreadAttributeList(nullptr,2,0,&bytes);
    std::vector<unsigned char> storage(bytes);
    auto list=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if(!InitializeProcThreadAttributeList(list,2,0,&bytes))win_error("Create helper attributes");
    struct Attributes {LPPROC_THREAD_ATTRIBUTE_LIST p;~Attributes(){DeleteProcThreadAttributeList(p);}} cleanup{list};
    // Avoid duplicate NUL handles in the restricted inheritance list.
    const SIZE_T count=stderr_copy?3:2;
    if(!UpdateProcThreadAttribute(list,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,handles,count*sizeof(HANDLE),nullptr,nullptr) ||
       !UpdateProcThreadAttribute(list,0,PROC_THREAD_ATTRIBUTE_JOB_LIST,&job.value,sizeof(HANDLE),nullptr,nullptr))win_error("Restrict helper inheritance/job");
    STARTUPINFOEXW startup{};startup.StartupInfo.cb=sizeof startup;startup.lpAttributeList=list;
    startup.StartupInfo.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;startup.StartupInfo.wShowWindow=SW_HIDE;
    startup.StartupInfo.hStdInput=null.value;startup.StartupInfo.hStdOutput=output_pipe.value;startup.StartupInfo.hStdError=handles[2];
    PROCESS_INFORMATION process{};
    // Suppress loader/open-file dialogs in this calling thread only, then restore.
    DWORD previous_mode=0;
    if(!SetThreadErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX,&previous_mode))win_error("Set helper launch error mode");
    const BOOL created=CreateProcessW(executable.c_str(),command.data(),nullptr,nullptr,TRUE,
        CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,nullptr,nullptr,&startup.StartupInfo,&process);
    const DWORD create_error=GetLastError();SetThreadErrorMode(previous_mode,nullptr);
    if(!created){SetLastError(create_error);win_error("Start owned helper");}
    Handle process_handle(process.hProcess),thread(process.hThread);
    CloseHandle(output_pipe.value);output_pipe.value=INVALID_HANDLE_VALUE;
    const auto start=GetTickCount64();size_t total=0;bool eof=false,ended=false;
    try {
        for(;;) {
            if(service && !service())throw std::runtime_error("Helper cancelled");
            if(GetTickCount64()-start>=timeout_ms)throw std::runtime_error("Helper timed out");
            DWORD available=0;
            if(!eof && !PeekNamedPipe(input.value,nullptr,0,nullptr,&available,nullptr)) {
                if(GetLastError()==ERROR_BROKEN_PIPE)eof=true;else win_error("Poll helper stdout");
            }
            if(available) {
                char chunk[4096];DWORD read=0;
                if(!ReadFile(input.value,chunk,(std::min)(DWORD(sizeof chunk),available),&read,nullptr))win_error("Read helper stdout");
                total+=read;if(total>max_output)throw std::runtime_error("Helper stdout limit exceeded");
                if(output)output(std::string_view(chunk,read));
                continue;
            }
            DWORD state=WaitForSingleObject(process_handle.value,0);
            if(state==WAIT_FAILED)win_error("Wait helper");
            if(state==WAIT_OBJECT_0 && !ended){TerminateJobObject(job.value,0);ended=true;}
            if(state==WAIT_OBJECT_0 && eof)break;
            Sleep(16);
        }
        DWORD code=0;if(!GetExitCodeProcess(process_handle.value,&code))win_error("Read helper exit code");
        // Terminate orphan descendants even after a successful root exit.
        if(!TerminateJobObject(job.value,code))win_error("Finish owned helper job");
        if(WaitForSingleObject(process_handle.value,5000)!=WAIT_OBJECT_0)throw std::runtime_error("Helper cleanup timed out");
        return code;
    } catch(...) {
        TerminateJobObject(job.value,1);WaitForSingleObject(process_handle.value,5000);throw;
    }
}
}
#endif
