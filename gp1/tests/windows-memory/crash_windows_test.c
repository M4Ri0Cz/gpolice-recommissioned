#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t g_eax=1,g_ecx=2,g_edx=3,g_esp=4,g_ebx=5,g_esi=6,g_edi=7,g_ebp=8,g_cur_func=0x401234;
uint32_t g_icall_trace[128],g_icall_from[128],g_icall_trace_idx;
size_t gp_crash_context_copy(char *out,size_t capacity) {
    static const char text[]="last_engine_state:\nsynthetic-state\n";
    size_t n=sizeof text-1;if(n>capacity)n=capacity;memcpy(out,text,n);return n;
}
int gp_crash_install(void);
size_t gp_crash_test_render(const EXCEPTION_POINTERS *,char *,size_t);
int gp_crash_test_write(HANDLE,const char *,size_t);

static void require(int ok,const char *message) { if(!ok){fprintf(stderr,"FAIL: %s\n",message);exit(1);} }
static int read_report(const wchar_t *path,char *out,size_t cap) {
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)return 0;DWORD n=0;int ok=ReadFile(h,out,(DWORD)(cap-1),&n,NULL);CloseHandle(h);if(!ok)return 0;out[n]=0;return (int)n;
}
int main(int argc,char **argv) {
    if(argc==3&&!strcmp(argv[1],"--child")) {
        wchar_t path[32768];int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,argv[2],-1,path,32768);
        if(!n)return 10;
        int fd=_wopen(path,_O_CREAT|_O_RDWR|_O_BINARY,_S_IREAD|_S_IWRITE);if(fd<0)return 11;
        char fd_text[24];snprintf(fd_text,sizeof fd_text,"%d",fd);if(_putenv_s("GP_CRASH_FD",fd_text))return 14;
        if(_putenv_s("GP_BUILD_SHA256","0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"))return 15;
        if(gp_crash_install())return 12;
        _close(fd); /* install owns a duplicated report handle */
        RaiseException(EXCEPTION_ACCESS_VIOLATION,0,2,(ULONG_PTR[]){1,0x12345678});
        return 13; /* A handled fatal exception must not resume execution. */
    }

    EXCEPTION_RECORD record;CONTEXT context;EXCEPTION_POINTERS pointers;
    memset(&record,0,sizeof record);memset(&context,0,sizeof context);
    record.ExceptionCode=EXCEPTION_ACCESS_VIOLATION;record.ExceptionAddress=(void *)(uintptr_t)0x123456789abcdef0ULL;
    record.NumberParameters=2;record.ExceptionInformation[0]=1;record.ExceptionInformation[1]=0x12345678;
    context.ContextFlags=CONTEXT_CONTROL|CONTEXT_INTEGER;context.Rip=0x1122334455667788ULL;context.Rsp=0x8877665544332211ULL;
    context.Rax=0xaabbccddeeff0011ULL;context.R15=0x1234;
    pointers.ExceptionRecord=&record;pointers.ContextRecord=&context;
    char report[16384];size_t n=gp_crash_test_render(&pointers,report,sizeof report);
    require(n>0&&n<sizeof report,"valid context report is bounded");report[n]=0;
    require(strstr(report,"exception_code=0xc0000005")&&strstr(report,"fault_address=0x0000000012345678"),"exception details present");
    require(strstr(report,"host_ip=0x1122334455667788")&&strstr(report,"host_sp=0x8877665544332211"),"x64 host instruction and stack pointers present");
    require(strstr(report,"rax=0xaabbccddeeff0011")&&strstr(report,"r15=0x0000000000001234"),"available host registers present");
    require(strstr(report,"eax=0x00000001")&&strstr(report,"guest_state=best-effort"),"guest snapshot remains separately labeled");
    n=gp_crash_test_render(NULL,report,64);require(n<=64,"missing context respects caller bound");
    require(gp_crash_test_write(INVALID_HANDLE_VALUE,"x",1)<0,"invalid output handle reports write failure");
    require(_putenv_s("GP_CRASH_FD","invalid")==0,"set invalid descriptor fixture");
    require(gp_crash_install()!=0,"invalid inherited report descriptor rejected");
    require(_putenv_s("GP_CRASH_FD","")==0,"clear invalid descriptor fixture");

    wchar_t directory[MAX_PATH],path[MAX_PATH];DWORD d=GetTempPathW(MAX_PATH,directory);require(d&&d<MAX_PATH,"private temporary directory available");
    require(GetTempFileNameW(directory,L"gpc",0,path)!=0,"private report fixture created");
    wchar_t module[MAX_PATH];DWORD m=GetModuleFileNameW(NULL,module,MAX_PATH);require(m&&m<MAX_PATH,"test executable path found");
    wchar_t command[32768];swprintf(command,32768,L"\"%s\" --child \"%s\"",module,path);
    STARTUPINFOW si={.cb=sizeof si};PROCESS_INFORMATION pi={0};
    require(CreateProcessW(NULL,command,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi)!=0,"isolated crashing child starts");
    WaitForSingleObject(pi.hProcess,10000);DWORD exit_code=0;GetExitCodeProcess(pi.hProcess,&exit_code);
    require(exit_code!=STILL_ACTIVE&&exit_code!=13,"fatal exception terminates the child");
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    int bytes=read_report(path,report,sizeof report);
    require(bytes>0&&strstr(report,"[gpolice-crash-v1]")&&strstr(report,"exception_code=0xc0000005")&&strstr(report,"build_sha256=0123456789abcdef"),"real isolated exception wrote owned report with build identity");
    DeleteFileW(path);
    puts("Windows crash report tests passed (synthetic context and isolated fatal exception)");
    return 0;
}
