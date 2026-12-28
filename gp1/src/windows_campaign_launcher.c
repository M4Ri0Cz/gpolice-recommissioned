/* Small portable bootstrap. No gameplay, Python, capture, job limit or timeout. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
enum { CAP=4096, LOG_LIMIT=1024*1024, LOG_FILES=4 };
static wchar_t root[CAP],profile[CAP],logs[CAP];
#ifdef GP_WINDOWS_VERSIONED_INSTALL
static int path(wchar_t *,const wchar_t *,const wchar_t *);
static int directory(const wchar_t *);
static int regular(const wchar_t *);
static wchar_t version_root[CAP];
static HANDLE install_guard=INVALID_HANDLE_VALUE;
static int installed_version(void){
    wchar_t state[CAP],guard[CAP],current[CAP],versions[CAP];char id[34]={0};
    if(!path(state,root,L".gpolice")||!directory(state)||
       !path(guard,state,L"runtime.guard")||!regular(guard)||
       !path(current,state,L"current.txt")||!regular(current)||
       !path(versions,state,L"versions")||!directory(versions))return 0;
    install_guard=CreateFileW(guard,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(install_guard==INVALID_HANDLE_VALUE)return 0;
    FILE *f=_wfopen(current,L"rb");size_t n=f?fread(id,1,sizeof id,f):0;if(f)fclose(f);
    if(n!=33||id[32]!='\n')return 0;
    for(unsigned i=0;i<32;i++)if(!((id[i]>='0'&&id[i]<='9')||(id[i]>='a'&&id[i]<='f')))return 0;
    id[32]=0;wchar_t tail[128];swprintf(tail,128,L".gpolice\\versions\\%hs",id);
    return path(version_root,root,tail)&&directory(version_root);
}
#endif
static FILE *log_file;
static size_t log_bytes;
static int path(wchar_t *out,const wchar_t *base,const wchar_t *tail){return swprintf(out,CAP,L"%ls\\%ls",base,tail)>0;}
static int directory(const wchar_t *p){DWORD a=GetFileAttributesW(p);return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY)&&!(a&FILE_ATTRIBUTE_REPARSE_POINT);}
static int regular(const wchar_t *p){DWORD a=GetFileAttributesW(p);return a!=INVALID_FILE_ATTRIBUTES&&!(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));}
static int rotate_log(void){
    if(log_file)fclose(log_file);log_file=NULL;
    wchar_t from[CAP],to[CAP],name[64];
    for(int i=LOG_FILES-1;i>0;i--){
        swprintf(name,64,L"runtime.%d.log",i);if(!path(to,logs,name))return 0;
        if(i==1)wcscpy(name,L"runtime.log");else swprintf(name,64,L"runtime.%d.log",i-1);
        if(!path(from,logs,name))return 0;
        DWORD a=GetFileAttributesW(from);
        if(a!=INVALID_FILE_ATTRIBUTES){if(!regular(from)||!MoveFileExW(from,to,MOVEFILE_REPLACE_EXISTING))return 0;}
    }
    if(!path(from,logs,L"runtime.log"))return 0;
    if(GetFileAttributesW(from)!=INVALID_FILE_ATTRIBUTES&&!regular(from))return 0;
    log_file=_wfopen(from,L"wb");log_bytes=0;return log_file!=NULL;
}
static void log_write(const char *bytes,size_t n){
    while(n&&log_file){size_t take=LOG_LIMIT-log_bytes;if(take>n)take=n;
        if(take&&fwrite(bytes,1,take,log_file)!=take){fclose(log_file);log_file=NULL;return;}
        log_bytes+=take;bytes+=take;n-=take;
        if(log_bytes==LOG_LIMIT&&!rotate_log())return;
    }
}
static int backup_save(const wchar_t *overlay){
    wchar_t source[CAP],target[CAP],name[64];
    for(int i=3;i>0;i--){
        swprintf(name,64,L"gpolice.sav.backup%d",i);if(!path(target,overlay,name))return 0;
        if(i==1)wcscpy(name,L"gpolice.sav");else swprintf(name,64,L"gpolice.sav.backup%d",i-1);
        if(!path(source,overlay,name))return 0;
        DWORD a=GetFileAttributesW(source);
        if(a!=INVALID_FILE_ATTRIBUTES&&(!regular(source)||!CopyFileW(source,target,FALSE)))return 0;
    }return 1;
}
static int dropped(const wchar_t *entry){
    return !_wcsnicmp(entry,L"GP_",3)||!_wcsnicmp(entry,L"HLE_",4)||!_wcsnicmp(entry,L"SDL_",4)||
      !_wcsnicmp(entry,L"RECOMP_",7)||!_wcsnicmp(entry,L"PATH=",5)||!_wcsnicmp(entry,L"TEMP=",5)||
      !_wcsnicmp(entry,L"TMP=",4)||!_wcsnicmp(entry,L"TMPDIR=",7);
}
static int env_compare(const void *a,const void *b){return _wcsicmp(*(const wchar_t *const *)a,*(const wchar_t *const *)b);}
static wchar_t *environment(const wchar_t *temp,const char *identity){
    wchar_t *original=GetEnvironmentStringsW();if(!original)return NULL;
    wchar_t system[CAP],extra[5][CAP];GetSystemDirectoryW(system,CAP);
    swprintf(extra[0],CAP,L"PATH=%ls",system);swprintf(extra[1],CAP,L"TEMP=%ls",temp);
    swprintf(extra[2],CAP,L"TMP=%ls",temp);swprintf(extra[3],CAP,L"TMPDIR=%ls",temp);
    swprintf(extra[4],CAP,L"GP_BUILD_SHA256=%hs",identity);
    size_t count=5,total=1;
    for(wchar_t *p=original;*p;p+=wcslen(p)+1)if(!dropped(p))count++;
    wchar_t **entries=calloc(count,sizeof *entries);if(!entries){FreeEnvironmentStringsW(original);return NULL;}
    size_t used=0;for(wchar_t *p=original;*p;p+=wcslen(p)+1)if(!dropped(p))entries[used++]=p;
    for(unsigned i=0;i<5;i++)entries[used++]=extra[i];
    qsort(entries,used,sizeof *entries,env_compare);
    for(size_t i=0;i<used;i++)total+=wcslen(entries[i])+1;
    wchar_t *block=calloc(total,sizeof *block),*next=block;
    if(block)for(size_t i=0;i<used;i++){size_t n=wcslen(entries[i])+1;memcpy(next,entries[i],n*sizeof *next);next+=n;}
    free(entries);FreeEnvironmentStringsW(original);return block;
}
static DWORD launch(int clean,int check){
    wchar_t exe[CAP],snapshot[CAP],data[CAP],overlay[CAP],ini[CAP],temp[CAP],lock_path[CAP],id_path[CAP];
    const wchar_t *game_root=root;
#ifdef GP_WINDOWS_VERSIONED_INSTALL
    game_root=version_root;
#endif
    if(!path(profile,root,clean?L"profiles\\new":L"profiles\\earned")||!directory(profile)||
       !path(overlay,profile,L"overlay")||!directory(overlay)||!path(logs,profile,L"logs")||!directory(logs)||
       !path(temp,profile,L"temp")||!directory(temp)||!path(ini,profile,L"GPoliceNative.ini")||!regular(ini)||
       !path(exe,game_root,L"app\\gpolice-native-windows.exe")||!regular(exe)||
       !path(snapshot,game_root,L"data\\original-v2.gpn")||!regular(snapshot)||
       !path(data,root,L"data\\game")||!directory(data)||!path(id_path,game_root,L"build-id.txt")||!regular(id_path)||
       !path(lock_path,profile,L"runtime.lock"))return 250;
    HANDLE lock=CreateFileW(lock_path,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(lock==INVALID_HANDLE_VALUE)return 250;
    char identity[256]={0};FILE *id=_wfopen(id_path,L"rb");size_t length=id?fread(identity,1,sizeof identity-1,id):0;if(id)fclose(id);
    if(length<64){CloseHandle(lock);return 250;}
    for(unsigned i=0;i<64;i++)if(!((identity[i]>='0'&&identity[i]<='9')||(identity[i]>='a'&&identity[i]<='f'))){CloseHandle(lock);return 250;}
    if(check){CloseHandle(lock);return 0;}
    if(!backup_save(overlay)||!rotate_log()){CloseHandle(lock);return 250;}
    const char *header="[campaign] build identity / source checkpoint:\n";
    log_write(header,strlen(header));log_write(identity,length);log_write("\n",1);
    identity[64]=0;wchar_t *env=environment(temp,identity);if(!env){CloseHandle(lock);return 250;}
    SECURITY_ATTRIBUTES sa={sizeof sa,NULL,TRUE};HANDLE read_pipe=NULL,write_pipe=NULL;
    if(!CreatePipe(&read_pipe,&write_pipe,&sa,0)){free(env);CloseHandle(lock);return 250;}
    SetHandleInformation(read_pipe,HANDLE_FLAG_INHERIT,0);
    HANDLE input=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,NULL);
    STARTUPINFOEXW startup={0};startup.StartupInfo.cb=sizeof startup;
    startup.StartupInfo.dwFlags=STARTF_USESTDHANDLES;startup.StartupInfo.hStdInput=input;
    startup.StartupInfo.hStdOutput=write_pipe;startup.StartupInfo.hStdError=write_pipe;
    SIZE_T bytes=0;InitializeProcThreadAttributeList(NULL,1,0,&bytes);
    startup.lpAttributeList=malloc(bytes);HANDLE inherited[]={input,write_pipe};
    int ready=startup.lpAttributeList&&InitializeProcThreadAttributeList(startup.lpAttributeList,1,0,&bytes);
    ready=ready&&UpdateProcThreadAttribute(startup.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,inherited,sizeof inherited,NULL,NULL);
    wchar_t command[32768];int formatted=swprintf(command,32768,L"\"%ls\" \"%ls\" \"%ls\" \"%ls\" \"%ls\"",exe,snapshot,data,overlay,ini);
    PROCESS_INFORMATION child={0};BOOL started=ready&&formatted>0&&CreateProcessW(exe,command,NULL,NULL,TRUE,
        CREATE_UNICODE_ENVIRONMENT|CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,env,root,&startup.StartupInfo,&child);
    if(ready)DeleteProcThreadAttributeList(startup.lpAttributeList);free(startup.lpAttributeList);free(env);
    CloseHandle(input);CloseHandle(write_pipe);
    DWORD result=250;
    if(started){CloseHandle(child.hThread);char buffer[8192];DWORD got;
        while(ReadFile(read_pipe,buffer,sizeof buffer,&got,NULL)&&got)log_write(buffer,got);
        WaitForSingleObject(child.hProcess,INFINITE);GetExitCodeProcess(child.hProcess,&result);CloseHandle(child.hProcess);
        char end[96];int n=snprintf(end,sizeof end,"\n[campaign] process exit=%lu\n",result);log_write(end,(size_t)n);
    }else {const char *message="[campaign] CreateProcess failed\n";log_write(message,strlen(message));}
    CloseHandle(read_pipe);if(log_file){fclose(log_file);log_file=NULL;}CloseHandle(lock);return result;
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE previous,LPWSTR command,int show){
    (void)instance;(void)previous;(void)command;(void)show;
    DWORD n=GetModuleFileNameW(NULL,root,CAP);if(!n||n>=CAP)return 250;
    wchar_t *slash=wcsrchr(root,L'\\');if(!slash)return 250;
    int clean=!_wcsicmp(slash+1,L"GPolice-New.exe"),check=0;*slash=0;
    int argc=0;LPWSTR *argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    for(int i=1;i<argc;i++){if(!wcscmp(argv[i],L"--check"))check=1;else if(!wcscmp(argv[i],L"--clean"))clean=1;else{LocalFree(argv);return 250;}}
    LocalFree(argv);DWORD result;
#ifdef GP_WINDOWS_VERSIONED_INSTALL
    result=installed_version()?launch(clean,check):250;
    if(install_guard!=INVALID_HANDLE_VALUE)CloseHandle(install_guard);
#else
    result=launch(clean,check);
#endif
    if(result==250&&!check)MessageBoxW(NULL,
#ifdef GP_WINDOWS_VERSIONED_INSTALL
        L"Cannot start this installation. Close Setup and another instance of this profile, then check the complete installation and writable profiles folder. Logs are in profiles\\earned\\logs (or profiles\\new\\logs).",
#else
        L"Cannot start this private installation. Close another instance of this profile, check the complete package and writable profiles folder. See TEST_BUILD_README.md.",
#endif
        L"G-Police private campaign build",MB_OK|MB_ICONERROR);
    return (int)result;
}
