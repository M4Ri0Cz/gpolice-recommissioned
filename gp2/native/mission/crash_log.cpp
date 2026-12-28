#ifdef _WIN32
#include "crash_log_windows.inc"
#else
#include "crash_log.hpp"
#include "../../../shared/crash_host.h"
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <csignal>
#include <fcntl.h>
#include <unistd.h>

namespace woj::mission {
namespace {
constexpr unsigned capacity=1536;
static_assert(std::atomic<unsigned>::is_always_lock_free);
struct Record {
    std::atomic<unsigned> generation{},length{},bytes[capacity]{};
    void publish(const std::string& text) {
        generation.fetch_add(1);
        const unsigned n=std::min<size_t>(capacity-1,text.size());
        for(unsigned i=0;i<n;++i)bytes[i].store(static_cast<unsigned char>(text[i]),std::memory_order_relaxed);
        length.store(n);generation.fetch_add(1);
    }
};
Record graphics,launch,window;
constexpr unsigned history_size=4;
Record activities[history_size];
std::atomic<unsigned> activity_count{};
static_assert(std::atomic<const char*>::is_always_lock_free);
std::atomic<const char*> operation{"startup"};
int report_fd=-1;
alignas(16) unsigned char signal_stack[65536];

struct Report {
    char data[12288];
    size_t size=0;
    void append(const char* s) {
        while(*s && size<sizeof data)data[size++]=*s++;
    }
    void snapshot(const Record& record) {
        const unsigned before=record.generation.load();
        if(!before)return;
        const size_t start=size;
        const unsigned n=std::min(record.length.load(),capacity);
        for(unsigned i=0;i<n && size<sizeof data;++i)data[size++]=char(record.bytes[i].load(std::memory_order_relaxed));
        if((before&1) || before!=record.generation.load()) {
            size=start;append("[diagnostic update interrupted]");
        }
        append("\n");
    }
    void write_to(int fd) const {
        if(fd<0)return;
        size_t offset=0;
        while(offset<size) {
            const auto n=write(fd,data+offset,size-offset);
            if(n<0 && errno==EINTR)continue;
            if(n<=0)break;
            offset+=size_t(n);
        }
    }
};
void report(const char* marker,const char* reason,const siginfo_t* info,const void* context) {
    Report out;
    out.append(marker);
    for(unsigned i=0;reason[i] && i<1536;++i)out.data[out.size++]=reason[i];
    out.append("\n");out.append(crash_host);
    crash_incident incident{};
    describe_incident(&incident,info,context);out.append(incident.data);
    out.append("main_operation=");out.append(operation.load());out.append("\n");
    out.snapshot(launch);out.snapshot(window);out.snapshot(graphics);
    const unsigned end=activity_count.load();
    for(unsigned i=end-std::min(end,history_size);i!=end;++i)out.snapshot(activities[i%history_size]);
    out.append("[end-woj-crash]\n");
    out.write_to(report_fd);out.write_to(STDERR_FILENO);
}
void fatal_signal(int sig,siginfo_t* info,void* context) {
    const char* name=sig==SIGSEGV?"SIGSEGV":sig==SIGABRT?"SIGABRT":sig==SIGBUS?"SIGBUS":sig==SIGILL?"SIGILL":"SIGFPE";
    report("[woj-crash] ",name,info,context);
    if(raise(sig))_exit(128+sig);
}
}
void install_crash_log(const std::filesystem::path& path) {
    collect_crash_host();
    if(report_fd>=0){::close(report_fd);report_fd=-1;}
    if(!path.empty()) {
        report_fd=::open(path.c_str(),O_WRONLY|O_CREAT|O_APPEND|O_CLOEXEC|O_NOFOLLOW,0600);
        if(report_fd<0)std::fprintf(stderr,"[diagnostics] Cannot open %s: crash diagnostics will use stderr\n",path.c_str());
    }
    stack_t stack{};stack.ss_sp=signal_stack;stack.ss_size=sizeof signal_stack;
    if(sigaltstack(&stack,nullptr))std::fprintf(stderr,"[diagnostics] Cannot install alternate signal stack\n");
    struct sigaction action{};action.sa_sigaction=fatal_signal;action.sa_flags=SA_SIGINFO|SA_RESETHAND|SA_ONSTACK;
    sigfillset(&action.sa_mask);
    for(const int sig:{SIGABRT,SIGSEGV,SIGBUS,SIGILL,SIGFPE})
        if(sigaction(sig,&action,nullptr))std::fprintf(stderr,"[diagnostics] Cannot install signal %d handler\n",sig);
}
void graphics_diagnostic(const std::string& text) {
    graphics.publish("[graphics-context] "+text);
    std::fprintf(stderr,"[graphics-context] %s\n",text.c_str());
}
void crash_operation(const char* literal) {operation.store(literal,std::memory_order_relaxed);}
void crash_window(const std::string& text) {window.publish("context_window="+text);}
void crash_launch(const std::string& text) {launch.publish("launch="+text);}
void crash_activity(const std::string& text) {
    const unsigned index=activity_count.load();
    struct timespec now{};
    clock_gettime(CLOCK_MONOTONIC,&now);
    const auto ms=(int64_t(now.tv_sec)-crash_started.tv_sec)*1000+(now.tv_nsec-crash_started.tv_nsec)/1000000;
    activities[index%history_size].publish("sample_ms="+std::to_string(ms)+" activity="+text.substr(0,384));
    activity_count.store(index+1);
}
void log_fatal_error(const char* text) {
    if(*crash_host)report("[woj-fatal] ",text,nullptr,nullptr);
}
}

#endif
