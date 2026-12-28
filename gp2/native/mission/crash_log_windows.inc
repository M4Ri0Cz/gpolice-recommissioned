// PE/Win32 backend. Do not compile proc/ELF/sigaltstack code on Windows.
#include "crash_log.hpp"
#include "platform/windows_host_file.hpp"
#include <array>
#include <atomic>
#include <cstdio>
#include <csignal>
namespace woj::mission {
namespace {
constexpr unsigned record_bytes=1536;
struct Breadcrumb {
    std::atomic<unsigned> generation{},length{};
    std::array<std::atomic<unsigned char>,record_bytes> bytes{};
    void publish(const std::string& text) {
        generation.fetch_add(1);const auto n=(std::min)(text.size(),size_t(record_bytes-1));
        for(size_t i=0;i<n;++i)bytes[i].store(static_cast<unsigned char>(text[i]),std::memory_order_relaxed);
        length.store(unsigned(n));generation.fetch_add(1);
    }
};
Breadcrumb launch,window,graphics,activities[4];
std::atomic<unsigned> activity_count{};
std::atomic<const char*> operation{"startup"};
HANDLE report_file=INVALID_HANDLE_VALUE;
ULONGLONG started=0;
std::atomic_flag reporting=ATOMIC_FLAG_INIT;
static_assert(std::atomic<unsigned char>::is_always_lock_free && std::atomic<const char*>::is_always_lock_free);
void report(const char* reason,DWORD code=0,const void* address=nullptr) {
    if(reporting.test_and_set())return;
    char text[12288];size_t used=0;
    auto append=[&](const char* s){while(*s && used<sizeof text)text[used++]=*s++;};
    append("[woj-crash] ");append(reason);append("\n");
    char host[256];std::snprintf(host,sizeof host,"backend=Win32 process_bits=%u pid=%lu thread=%lu exception=0x%08lx address=%p uptime_ms=%llu\n",
        unsigned(sizeof(void*)*8),GetCurrentProcessId(),GetCurrentThreadId(),code,address,GetTickCount64()-started);append(host);
    append("main_operation=");append(operation.load());append("\n");
    auto snapshot=[&](const Breadcrumb& record) {
        unsigned before=record.generation.load();if(!before)return;
        size_t previous=used;unsigned count=(std::min)(record.length.load(),record_bytes);
        for(unsigned i=0;i<count && used<sizeof text;++i)text[used++]=char(record.bytes[i].load(std::memory_order_relaxed));
        if(before&1 || before!=record.generation.load()){used=previous;append("[diagnostic update interrupted]");}
        append("\n");
    };
    snapshot(launch);snapshot(window);snapshot(graphics);
    unsigned end=activity_count.load();for(unsigned i=end-(std::min)(end,4u);i!=end;++i)snapshot(activities[i%4]);
    append("[end-woj-crash]\n");
    for(auto fd:{report_file,GetStdHandle(STD_ERROR_HANDLE)})if(fd && fd!=INVALID_HANDLE_VALUE) {
        size_t at=0;while(at<used){DWORD n=0;if(!WriteFile(fd,text+at,DWORD(used-at),&n,nullptr)||!n)break;at+=n;}
    }
    reporting.clear();
}
LONG WINAPI exception_filter(EXCEPTION_POINTERS* error) {
    report("Unhandled Windows exception",error->ExceptionRecord->ExceptionCode,error->ExceptionRecord->ExceptionAddress);
    return EXCEPTION_CONTINUE_SEARCH;
}
void abort_handler(int) {report("SIGABRT");std::_Exit(3);}
}
void install_crash_log(const std::filesystem::path& path) {
    started=GetTickCount64();if(report_file!=INVALID_HANDLE_VALUE)CloseHandle(report_file);report_file=INVALID_HANDLE_VALUE;
    if(!path.empty()) {
        report_file=CreateFileW(path.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ,nullptr,OPEN_ALWAYS,
            FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        FILE_ATTRIBUTE_TAG_INFO info{};
        if(report_file!=INVALID_HANDLE_VALUE && (!GetFileInformationByHandleEx(report_file,FileAttributeTagInfo,&info,sizeof info) || info.FileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)) {
            CloseHandle(report_file);report_file=INVALID_HANDLE_VALUE;
        }
        if(report_file==INVALID_HANDLE_VALUE)std::fputs("[diagnostics] Cannot open GP2 crash log; using stderr\n",stderr);
    }
    SetUnhandledExceptionFilter(exception_filter);std::signal(SIGABRT,abort_handler);
}
void graphics_diagnostic(const std::string& text){graphics.publish("[graphics-context] "+text);std::fprintf(stderr,"[graphics-context] %s\n",text.c_str());}
void crash_operation(const char* literal){operation.store(literal);}
void crash_window(const std::string& text){window.publish("context_window="+text);}
void crash_launch(const std::string& text){launch.publish("launch="+text);}
void crash_activity(const std::string& text) {
    unsigned n=activity_count.load();activities[n%4].publish("sample_ms="+std::to_string(GetTickCount64()-started)+" activity="+text.substr(0,384));activity_count.store(n+1);
}
void log_fatal_error(const char* text){report(text);}
}
