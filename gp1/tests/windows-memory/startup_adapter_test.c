#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "windows_startup.h"
#include "host_path_io.h"

static void append(wchar_t *out, size_t capacity, const wchar_t *part) {
    size_t n=wcslen(out),m=wcslen(part);
    if(n+m+1>capacity) abort();
    wcscpy(out+n,part);
}
static char *utf8(const wchar_t *wide) {
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide,-1,NULL,0,NULL,NULL);
    if(!n)abort();char *text=malloc((size_t)n);if(!text)abort();
    if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide,-1,text,n,NULL,NULL))abort();
    return text;
}
static int same_path(const char *a,const char *b) {
    int an=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,a,-1,NULL,0);
    int bn=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,b,-1,NULL,0);
    if(!an||!bn)return 0;
    wchar_t *aw=malloc((size_t)an*sizeof *aw),*bw=malloc((size_t)bn*sizeof *bw);
    if(!aw||!bw)abort();MultiByteToWideChar(CP_UTF8,0,a,-1,aw,an);MultiByteToWideChar(CP_UTF8,0,b,-1,bw,bn);
    int same=CompareStringOrdinal(aw,-1,bw,-1,TRUE)==CSTR_EQUAL;free(aw);free(bw);return same;
}
int main(void) {
    wchar_t *args[]={L"G-Police.exe",L"D:\\Hry\\Žluťoučký kůň\\nastavení.ini",L"quotes \" and spaces",L""};
    char **utf8_args=gp_windows_utf8_arguments(4,args);
    char *expected=utf8(args[1]);
    if(!utf8_args||strcmp(utf8_args[1],expected)||strcmp(utf8_args[2],"quotes \" and spaces")||*utf8_args[3]||utf8_args[4])abort();
    free(expected);gp_windows_free_arguments(4,utf8_args);
    if(!SetEnvironmentVariableW(L"GP_TEST_HOST_UTF8_PATH",args[1]))abort();
    char *env_path=gp_host_getenv_path("GP_TEST_HOST_UTF8_PATH"),*env_expected=utf8(args[1]);
    if(!env_path||strcmp(env_path,env_expected))abort();free(env_path);free(env_expected);
    if(!SetEnvironmentVariableW(L"GP_TEST_HOST_UTF8_PATH",NULL)||gp_host_getenv_path("GP_TEST_HOST_UTF8_PATH"))abort();
    wchar_t invalid[]={0xd800,0};wchar_t *bad[]={L"valid",invalid};
    if(gp_windows_utf8_arguments(2,bad)||gp_windows_utf8_arguments(0,args)||gp_windows_utf8_arguments(1,NULL))abort();
    if(gp_host_fopen("invalid-\xff","wb")||gp_host_access("invalid-\xff",0)==0)abort();
    wchar_t root[32768],temp[MAX_PATH],outer[32768],cwd[32768];
    DWORD n=GetTempPathW(MAX_PATH,temp);if(!n||n>=MAX_PATH)abort();
    if(!GetTempFileNameW(temp,L"gpa",0,outer))abort();
    if(!DeleteFileW(outer)||!CreateDirectoryW(outer,NULL))abort();
    wcscpy(root,outer);
    append(root,32768,L"\\G-Police-é-漢字");
    if(!CreateDirectoryW(root,NULL))abort();
    if(!GetCurrentDirectoryW(32768,cwd))abort();
    char *module=gp_windows_executable_path();
    if(!module)abort();
    char *module_resolved=gp_windows_resolve_existing_path(module);
    if(!module_resolved)abort();
    free(module);free(module_resolved);
    if(!SetCurrentDirectoryW(outer))abort();
    /* Create a nested path beyond MAX_PATH using Win32 extended names. */
    wchar_t extended[32780],directories[3][1024];swprintf(extended,32780,L"\\\\?\\%s",root);
    for(int i=0;i<3;i++){
        wchar_t segment[100];swprintf(segment,100,L"\\segment-%02d-abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789",i);
        append(extended,32780,segment);if(!CreateDirectoryW(extended,NULL))abort();if(wcslen(extended)>=1024)abort();wcscpy(directories[i],extended);
    }
    append(extended,32780,L"\\launch.ini");
    char *long_utf8=utf8(extended);
    FILE *f=gp_host_fopen(long_utf8,"wb");if(!f)abort();
    if(fwrite("durable",1,7,f)!=7||fflush(f)||gp_windows_flush_file(f))abort();
    intptr_t os=_get_osfhandle(_fileno(f));if(os==-1||GetFileType((HANDLE)os)==FILE_TYPE_UNKNOWN)abort();
    if(fclose(f))abort();
    if(gp_host_access(long_utf8,0))abort();
    f=gp_host_fopen(long_utf8,"rb");char bytes[8]={0};
    if(!f||fread(bytes,1,7,f)!=7||strcmp(bytes,"durable")||fclose(f))abort();
    free(long_utf8);
    if(!SetCurrentDirectoryW(outer))abort();
    char *relative_directory=utf8(L"G-Police-é-漢字\\segment-00-abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789");
    char *absolute_directory=utf8(directories[0]);
    char *resolved_directory=gp_windows_resolve_existing_path(relative_directory);
    if(!resolved_directory||!same_path(resolved_directory,absolute_directory))abort();
    free(relative_directory);free(absolute_directory);free(resolved_directory);
    char *asset_relative=utf8(L"G-Police-é-漢字\\..\\assets\\fonts\\missing.bin");
    wchar_t asset_expected_wide[32768];wcscpy(asset_expected_wide,outer);append(asset_expected_wide,32768,L"\\assets\\fonts\\missing.bin");
    char *asset_expected=utf8(asset_expected_wide),*asset_absolute=gp_windows_absolute_path(asset_relative);
    if(!asset_absolute||!same_path(asset_absolute,asset_expected))abort();
    free(asset_relative);free(asset_expected);free(asset_absolute);
    char *relative=utf8(L"G-Police-é-漢字\\segment-00-abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789\\segment-01-abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789\\segment-02-abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789\\launch.ini");
    char *absolute=utf8(extended),*resolved=gp_windows_resolve_existing_path(relative);
    if(!resolved||!same_path(resolved,absolute)||strlen(resolved)<MAX_PATH)abort();
    char *absolute_lexical=gp_windows_absolute_path(relative);
    if(!absolute_lexical||strlen(absolute_lexical)<MAX_PATH)abort();
    char *resolved_again=gp_windows_resolve_existing_path(absolute_lexical);
    if(!resolved_again||!same_path(resolved,resolved_again))abort();
    free(relative);free(absolute);free(resolved);free(absolute_lexical);free(resolved_again);
    char *missing=gp_windows_resolve_existing_path("this-file-does-not-exist.gpn");
    if(missing)abort();
    FILE *read_only=_wfopen(extended,L"rb");if(!read_only)abort();
    if(gp_windows_flush_file(read_only)==0)abort();
    if(fclose(read_only))abort();
    if(gp_windows_flush_file(NULL)==0)abort();
    SIZE_T working=0,commit=0;DWORD page=0;
    if(gp_windows_process_memory(GetCurrentProcess(),&working,&commit,&page)||!working||!commit||!page)abort();
    HANDLE denied=OpenProcess(SYNCHRONIZE,FALSE,GetCurrentProcessId());if(!denied)abort();
    if(gp_windows_process_memory(denied,&working,&commit,&page)==0)abort();
    CloseHandle(denied);
    /* Remove the private tree from deepest child upwards. */
    if(!DeleteFileW(extended))abort();
    for(int i=2;i>=0;i--)if(!RemoveDirectoryW(directories[i]))abort();
    if(!RemoveDirectoryW(root)||!SetCurrentDirectoryW(cwd)||!RemoveDirectoryW(outer))abort();
    puts("Windows startup adapters: Unicode and long paths, final/missing path handling, flush ownership/failure, and memory counters passed");
    return 0;
}
