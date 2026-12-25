#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include "crash.h"
#include "crash_context.h"
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <errno.h>
#include <io.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* The host CONTEXT is diagnostic host state. It is never presented as the
 * recomcompiled program's 32-bit guest register file. */
extern uint32_t g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_ebp,g_cur_func;
extern uint32_t g_icall_trace[128],g_icall_from[128],g_icall_trace_idx;
enum { REPORT_CAPACITY=16384 };
typedef struct { char bytes[REPORT_CAPACITY]; size_t length; } CrashBuffer;
static volatile LONG handling;
static HANDLE report_handle=INVALID_HANDLE_VALUE;
static DWORD main_thread_id;
static char build[65]="not supplied by launcher";

static void put(CrashBuffer *b,const char *text) {
    while(*text && b->length<sizeof b->bytes)b->bytes[b->length++]=*text++;
}
static void hex(CrashBuffer *b,uint64_t value,unsigned width) {
    put(b,"0x");
    for(unsigned i=width;i>0;i--)if(b->length<sizeof b->bytes)
        b->bytes[b->length++]="0123456789abcdef"[(value>>((i-1)*4))&15];
}
static void decimal(CrashBuffer *b,uint64_t value) {
    char digits[24];unsigned n=0;
    do { digits[n++]=(char)('0'+value%10);value/=10; } while(value&&n<sizeof digits);
    while(n&&b->length<sizeof b->bytes)b->bytes[b->length++]=digits[--n];
}
static void field(CrashBuffer *b,const char *name,uint32_t value) {
    put(b,name);hex(b,value,8);put(b," ");
}

/* Shared by the real exception filter and synthetic-context tests. */
static size_t render_exception(const EXCEPTION_POINTERS *p,char *out,size_t capacity) {
    if(!out||!capacity)return 0;
    CrashBuffer b={0};
    put(&b,"\n[gpolice-crash-v1]\nbuild_sha256=");put(&b,build);
    put(&b,"\npid=");decimal(&b,GetCurrentProcessId());put(&b," exception_code=");
    if(p&&p->ExceptionRecord)hex(&b,p->ExceptionRecord->ExceptionCode,8);else put(&b,"unavailable");
    put(&b," exception_address=");
    if(p&&p->ExceptionRecord)hex(&b,(uintptr_t)p->ExceptionRecord->ExceptionAddress,sizeof(uintptr_t)*2);else put(&b,"unavailable");
    if(p&&p->ExceptionRecord) {
        put(&b," exception_flags=");hex(&b,p->ExceptionRecord->ExceptionFlags,8);
        put(&b," exception_parameters=");decimal(&b,p->ExceptionRecord->NumberParameters);
        if(p->ExceptionRecord->ExceptionCode==EXCEPTION_ACCESS_VIOLATION&&p->ExceptionRecord->NumberParameters>=2) {
            put(&b," access_type=");decimal(&b,p->ExceptionRecord->ExceptionInformation[0]);
            put(&b," fault_address=");hex(&b,p->ExceptionRecord->ExceptionInformation[1],sizeof(uintptr_t)*2);
        }
    }
#if defined(_M_X64) || defined(__x86_64__)
    if(p&&p->ContextRecord&&(p->ContextRecord->ContextFlags&CONTEXT_CONTROL)) {
        put(&b,"\nhost_ip=");hex(&b,p->ContextRecord->Rip,16);
        put(&b," host_sp=");hex(&b,p->ContextRecord->Rsp,16);
    } else put(&b,"\nhost_context=unavailable");
    if(p&&p->ContextRecord&&(p->ContextRecord->ContextFlags&CONTEXT_INTEGER)) {
        put(&b,"\nhost_registers");
        put(&b," rax=");hex(&b,p->ContextRecord->Rax,16);put(&b," rcx=");hex(&b,p->ContextRecord->Rcx,16);
        put(&b," rdx=");hex(&b,p->ContextRecord->Rdx,16);put(&b," rbx=");hex(&b,p->ContextRecord->Rbx,16);
        put(&b," rsi=");hex(&b,p->ContextRecord->Rsi,16);put(&b," rdi=");hex(&b,p->ContextRecord->Rdi,16);
        put(&b," rbp=");hex(&b,p->ContextRecord->Rbp,16);put(&b," r8=");hex(&b,p->ContextRecord->R8,16);
        put(&b," r9=");hex(&b,p->ContextRecord->R9,16);put(&b," r10=");hex(&b,p->ContextRecord->R10,16);
        put(&b," r11=");hex(&b,p->ContextRecord->R11,16);put(&b," r12=");hex(&b,p->ContextRecord->R12,16);
        put(&b," r13=");hex(&b,p->ContextRecord->R13,16);put(&b," r14=");hex(&b,p->ContextRecord->R14,16);
        put(&b," r15=");hex(&b,p->ContextRecord->R15,16);
    } else put(&b,"\nhost_registers=unavailable");
#endif
    put(&b,"\nthread=");put(&b,GetCurrentThreadId()==main_thread_id?"main":"worker");
    put(&b,"\nguest_state=best-effort shared 32-bit machine snapshot; not the Windows host context or a native backtrace\n");
    field(&b,"function=",g_cur_func);put(&b,"\n");
    field(&b,"eax=",g_eax);field(&b,"ecx=",g_ecx);field(&b,"edx=",g_edx);field(&b,"ebx=",g_ebx);put(&b,"\n");
    field(&b,"esp=",g_esp);field(&b,"ebp=",g_ebp);field(&b,"esi=",g_esi);field(&b,"edi=",g_edi);put(&b,"\n");
    uint32_t end=g_icall_trace_idx,count=end<32?end:32;
    put(&b,"recent_indirect_calls_oldest_first (from -> target):\n");
    for(uint32_t i=end-count;i!=end;i++) {hex(&b,g_icall_from[i&127],8);put(&b," -> ");hex(&b,g_icall_trace[i&127],8);put(&b,"\n");}
    b.length+=gp_crash_context_copy(b.bytes+b.length,sizeof b.bytes-b.length);
    put(&b,"[end-gpolice-crash]\n");
    size_t n=b.length<capacity?b.length:capacity;
    memcpy(out,b.bytes,n);return n;
}
static int write_report(HANDLE handle,const char *bytes,size_t length) {
    if(!handle||handle==INVALID_HANDLE_VALUE)return -1;
    size_t offset=0;for(unsigned attempt=0;offset<length&&attempt<8;attempt++) {
        DWORD written=0;DWORD count=(DWORD)((length-offset)>MAXDWORD?MAXDWORD:length-offset);
        if(!WriteFile(handle,bytes+offset,count,&written,NULL)||!written)return -1;
        offset+=written;
    }
    return offset==length?0:-1;
}
static int owned_regular_report(HANDLE handle) {
    BY_HANDLE_FILE_INFORMATION info;if(GetFileType(handle)!=FILE_TYPE_DISK||!GetFileInformationByHandle(handle,&info)||
        (info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))return 0;
    PSID owner=NULL;PSECURITY_DESCRIPTOR descriptor=NULL;
    if(GetSecurityInfo(handle,SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION,&owner,NULL,NULL,NULL,&descriptor)!=ERROR_SUCCESS)return 0;
    HANDLE token=NULL;DWORD bytes=0;int owned=0;
    if(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token)) {
        GetTokenInformation(token,TokenUser,NULL,0,&bytes);
        TOKEN_USER *user=bytes?malloc(bytes):NULL;
        if(user&&GetTokenInformation(token,TokenUser,user,bytes,&bytes))owned=EqualSid(owner,user->User.Sid)!=0;
        free(user);CloseHandle(token);
    }
    LocalFree(descriptor);return owned;
}
static LONG WINAPI crashed(EXCEPTION_POINTERS *p) {
    DWORD code=p&&p->ExceptionRecord?p->ExceptionRecord->ExceptionCode:EXCEPTION_NONCONTINUABLE_EXCEPTION;
    if(InterlockedCompareExchange(&handling,1,0))TerminateProcess(GetCurrentProcess(),code);
    char report[REPORT_CAPACITY];size_t n=render_exception(p,report,sizeof report);
    write_report(GetStdHandle(STD_ERROR_HANDLE),report,n);
    write_report(report_handle,report,n);
    /* Let Windows perform its normal unhandled-exception termination. */
    return EXCEPTION_EXECUTE_HANDLER;
}
int gp_crash_install(void) {
    const char *sha=getenv("GP_BUILD_SHA256"),*fd_text=getenv("GP_CRASH_FD");
    if(sha&&strlen(sha)==64) {unsigned i=0;for(;i<64&&((sha[i]>='0'&&sha[i]<='9')||(sha[i]>='a'&&sha[i]<='f'));i++){}if(i==64)memcpy(build,sha,65);}
    if(fd_text&&*fd_text) {
        char *end;errno=0;long fd=strtol(fd_text,&end,10);
        if(errno||*end||fd<3||fd>0x7fffffff) {errno=EINVAL;return -1;}
        intptr_t raw=_get_osfhandle((int)fd);
        if(raw==-1) {errno=EINVAL;return -1;}
        HANDLE source=(HANDLE)raw,duplicate=NULL;
        if(!owned_regular_report(source)||!DuplicateHandle(GetCurrentProcess(),source,GetCurrentProcess(),&duplicate,0,FALSE,DUPLICATE_SAME_ACCESS)) {errno=EINVAL;return -1;}
        report_handle=duplicate;
    }
    main_thread_id=GetCurrentThreadId();
    ULONG stack_guarantee=64u*1024u;if(!SetThreadStackGuarantee(&stack_guarantee)){DWORD error=GetLastError();if(report_handle!=INVALID_HANDLE_VALUE){CloseHandle(report_handle);report_handle=INVALID_HANDLE_VALUE;}errno=error==ERROR_NOT_ENOUGH_MEMORY?ENOMEM:EIO;return -1;}
    SetUnhandledExceptionFilter(crashed);
    return 0;
}
void gp_crash_exit_status(int status) {
    CrashBuffer b={0};
    put(&b,"[gpolice-exit] status=");decimal(&b,(unsigned)status);
    put(&b,"\nbuild_sha256=");put(&b,build);put(&b,"\n");
    b.length+=gp_crash_context_copy(b.bytes+b.length,sizeof b.bytes-b.length);
    put(&b,"[end-gpolice-crash]\n");
    write_report(GetStdHandle(STD_ERROR_HANDLE),b.bytes,b.length);
    write_report(report_handle,b.bytes,b.length);
}
#ifdef GP_CRASH_TESTING
size_t gp_crash_test_render(const EXCEPTION_POINTERS *p,char *out,size_t capacity) { return render_exception(p,out,capacity); }
int gp_crash_test_write(HANDLE h,const char *s,size_t n) { return write_report(h,s,n); }
#endif
#else
#include "crash.h"
#include "crash_context.h"
#include "../../shared/crash_host.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>

/* The runtime owns this diagnostic state. No guest address is dereferenced. */
extern uint32_t g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_ebp,g_cur_func;
extern uint32_t g_icall_trace[128],g_icall_from[128],g_icall_trace_idx;
_Static_assert(ATOMIC_INT_LOCK_FREE==2,"Crash guard requires lock-free atomics");
static atomic_uint handling;
static int report_fd=-1;
static char build[65]="not supplied by launcher";
static unsigned char alternate_stack[64*1024] __attribute__((aligned(16)));
static pthread_t main_thread;
typedef struct {char bytes[16384];size_t length;} buffer;

/* Small local formatters: no stdio, malloc, locks, locale or unwind machinery. */
static void put(buffer *b,const char *text) {
    while(*text && b->length<sizeof b->bytes)b->bytes[b->length++]=*text++;
}
static void hex(buffer *b,uint64_t value,unsigned width) {
    put(b,"0x");
    for(unsigned i=width;i>0;i--) {
        char c="0123456789abcdef"[(value>>((i-1)*4))&15];
        if(b->length<sizeof b->bytes)b->bytes[b->length++]=c;
    }
}
static void decimal(buffer *b,int value) {
    char digits[16];unsigned n=0,v;
    if(value<0){put(b,"-");v=0u-(unsigned)value;}else v=(unsigned)value;
    do {digits[n++]=(char)('0'+v%10);v/=10;}while(v && n<sizeof digits);
    while(n && b->length<sizeof b->bytes)b->bytes[b->length++]=digits[--n];
}
static void field(buffer *b,const char *key,uint32_t value) {put(b,key);hex(b,value,8);put(b," ");}
static void emit(int fd,const buffer *b) {
    size_t offset=0;
    for(int attempt=0;fd>=0 && offset<b->length && attempt<8;attempt++) {
        ssize_t n=write(fd,b->bytes+offset,b->length-offset);
        if(n>0)offset+=(size_t)n;else if(n<0 && errno==EINTR)continue;else break;
    }
}
static const char *signal_name(int sig) {
    switch(sig){case SIGABRT:return "SIGABRT";case SIGSEGV:return "SIGSEGV";
    case SIGBUS:return "SIGBUS";case SIGILL:return "SIGILL";case SIGFPE:return "SIGFPE";default:return "UNKNOWN";}
}
static void crashed(int sig,siginfo_t *info,void *context) {
    if(atomic_exchange_explicit(&handling,1,memory_order_relaxed))_exit(128+sig);
    buffer b={.length=0};
    put(&b,"\n[gpolice-crash-v1]\nbuild_sha256=");put(&b,build);
    put(&b,"\nsignal=");put(&b,signal_name(sig));put(&b," number=");decimal(&b,sig);put(&b,"\n");
    put(&b,crash_host);
    crash_incident incident={0};
    describe_incident(&incident,info,context);put(&b,incident.data);
    /* Linux pthread_t is scalar; avoid pthread_equal, which is not in the
     * POSIX async-signal-safe list. pthread_self is explicitly permitted. */
    put(&b,"\nthread=");put(&b,pthread_self()==main_thread?"main":"worker");
    put(&b,"\nguest_state=best-effort shared machine snapshot; not a native backtrace\n");
    field(&b,"function=",g_cur_func);put(&b,"\n");
    field(&b,"eax=",g_eax);field(&b,"ecx=",g_ecx);field(&b,"edx=",g_edx);field(&b,"ebx=",g_ebx);put(&b,"\n");
    field(&b,"esp=",g_esp);field(&b,"ebp=",g_ebp);field(&b,"esi=",g_esi);field(&b,"edi=",g_edi);put(&b,"\n");
    uint32_t end=g_icall_trace_idx,count=end<32?end:32;
    put(&b,"recent_indirect_calls_oldest_first (from -> target):\n");
    for(uint32_t i=end-count;i!=end;i++) {
        hex(&b,g_icall_from[i&127],8);put(&b," -> ");hex(&b,g_icall_trace[i&127],8);put(&b,"\n");
    }
    b.length+=gp_crash_context_copy(b.bytes+b.length,sizeof b.bytes-b.length);
    put(&b,"[end-gpolice-crash]\n");
    emit(report_fd,&b);emit(STDERR_FILENO,&b);
    /* SA_RESETHAND restored the default action. Queue the original signal on
     * this thread; it terminates on handler return with the original status. */
    if(raise(sig))_exit(128+sig);
}

int gp_crash_install(void) {
    const char *sha=getenv("GP_BUILD_SHA256"),*fd_text=getenv("GP_CRASH_FD");
    if(sha) {
        unsigned i=0;
        for(;i<64 && ((sha[i]>='0'&&sha[i]<='9')||(sha[i]>='a'&&sha[i]<='f'));i++);
        if(i==64 && !sha[i]) {for(i=0;i<64;i++)build[i]=sha[i];build[64]=0;}
    }
    if(fd_text && *fd_text) {
        char *end;errno=0;long n=strtol(fd_text,&end,10);struct stat st;
        if(errno || *end || n<3 || n>0x7fffffff || fstat((int)n,&st) || !S_ISREG(st.st_mode) || st.st_uid!=geteuid()) {errno=EINVAL;return -1;}
        report_fd=fcntl((int)n,F_DUPFD_CLOEXEC,3);
        if(report_fd<0)return -1;
    }
    collect_crash_host();
    main_thread=pthread_self();
    stack_t stack={.ss_sp=alternate_stack,.ss_size=sizeof alternate_stack,.ss_flags=0};
    if(sigaltstack(&stack,NULL))return -1;
    struct sigaction action={.sa_sigaction=crashed,.sa_flags=SA_SIGINFO|SA_ONSTACK|SA_RESETHAND};
    sigfillset(&action.sa_mask);
    const int signals[]={SIGABRT,SIGSEGV,SIGBUS,SIGILL,SIGFPE};
    for(unsigned i=0;i<sizeof signals/sizeof signals[0];i++)if(sigaction(signals[i],&action,NULL))return -1;
    return 0;
}

void gp_crash_exit_status(int status) {
    buffer b={.length=0};
    put(&b,"[gpolice-exit] status=");decimal(&b,status);put(&b,"\nbuild_sha256=");put(&b,build);put(&b,"\n");
    put(&b,crash_host);
    crash_incident incident={0};
    describe_incident(&incident,NULL,NULL);put(&b,incident.data);
    b.length+=gp_crash_context_copy(b.bytes+b.length,sizeof b.bytes-b.length);
    put(&b,"[end-gpolice-crash]\n");
    emit(report_fd,&b);emit(STDERR_FILENO,&b);
}
#endif
