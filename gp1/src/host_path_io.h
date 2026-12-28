/* Host paths are UTF-8. Never apply this conversion to guest A-API strings. */
#ifndef GP_HOST_PATH_IO_H
#define GP_HOST_PATH_IO_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <io.h>
#include <stdlib.h>
#include <errno.h>
static inline wchar_t *gp_host_wide_path(const char *text) {
    if(!text){errno=EINVAL;return NULL;}
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,NULL,0);
    if(!n){errno=EINVAL;return NULL;}
    wchar_t *wide=malloc((size_t)n*sizeof *wide);
    if(!wide){errno=ENOMEM;return NULL;}
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,wide,n)){free(wide);errno=EINVAL;return NULL;}
    return wide;
}
static inline FILE *gp_host_fopen(const char *path,const char *mode) {
    wchar_t *wide=gp_host_wide_path(path);if(!wide)return NULL;
    wchar_t *wmode=gp_host_wide_path(mode);if(!wmode){free(wide);return NULL;}
    FILE *f=_wfopen(wide,wmode);free(wmode);free(wide);return f;
}
static inline int gp_host_access(const char *path,int mode) {
    wchar_t *wide=gp_host_wide_path(path);if(!wide)return -1;
    int result=_waccess(wide,mode);free(wide);return result;
}
/* Caller owns the UTF-8 copy. Getenv's Windows ANSI value is not a host path. */
static inline char *gp_host_getenv_path(const char *name) {
    wchar_t *key=gp_host_wide_path(name);if(!key)return NULL;
    DWORD count=GetEnvironmentVariableW(key,NULL,0);if(!count){free(key);return NULL;}
    wchar_t *wide=malloc((size_t)count*sizeof *wide);if(!wide){free(key);errno=ENOMEM;return NULL;}
    DWORD n=GetEnvironmentVariableW(key,wide,count);free(key);
    if(!n||n>=count){free(wide);errno=EINVAL;return NULL;}
    int bytes=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide,-1,NULL,0,NULL,NULL);
    if(!bytes){free(wide);errno=EINVAL;return NULL;}
    char *result=malloc((size_t)bytes);if(!result){free(wide);errno=ENOMEM;return NULL;}
    if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide,-1,result,bytes,NULL,NULL)){free(wide);free(result);errno=EINVAL;return NULL;}
    free(wide);return result;
}
#else
#include <unistd.h>
static inline FILE *gp_host_fopen(const char *path,const char *mode){return fopen(path,mode);}
static inline int gp_host_access(const char *path,int mode){return access(path,mode);}
static inline char *gp_host_getenv_path(const char *name){
    const char *value=getenv(name);if(!value)return NULL;
    size_t n=strlen(value)+1;char *copy=malloc(n);if(copy)memcpy(copy,value,n);return copy;
}
#endif
#endif
