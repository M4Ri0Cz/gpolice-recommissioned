#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include "windows_demo_storage.h"
#include <windows.h>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <wchar.h>

static wchar_t *to_wide(const char *text) {
    if(!text){errno=EINVAL;return NULL;}
    int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,NULL,0);
    if(!count){errno=EINVAL;return NULL;}
    wchar_t *wide=malloc((size_t)count*sizeof *wide);if(!wide){errno=ENOMEM;return NULL;}
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,wide,count)){free(wide);errno=EINVAL;return NULL;}
    return wide;
}
static char *to_utf8(const wchar_t *wide) {
    int count=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide,-1,NULL,0,NULL,NULL);
    if(!count){errno=EINVAL;return NULL;}
    char *text=malloc((size_t)count);if(!text){errno=ENOMEM;return NULL;}
    if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide,-1,text,count,NULL,NULL)){free(text);errno=EINVAL;return NULL;}
    return text;
}
static void set_errno(DWORD e) {
    switch(e){case ERROR_FILE_NOT_FOUND:case ERROR_PATH_NOT_FOUND:errno=ENOENT;break;
    case ERROR_FILE_EXISTS:case ERROR_ALREADY_EXISTS:errno=EEXIST;break;
    case ERROR_ACCESS_DENIED:case ERROR_SHARING_VIOLATION:errno=EACCES;break;
    case ERROR_INVALID_NAME:case ERROR_BAD_PATHNAME:errno=EINVAL;break;
    case ERROR_FILENAME_EXCED_RANGE:errno=ENAMETOOLONG;break;
    case ERROR_NOT_ENOUGH_MEMORY:case ERROR_OUTOFMEMORY:errno=ENOMEM;break;
    default:errno=EIO;break;}
}
int gp_demo_storage_mkdir(const char *path) {
    wchar_t *wide=to_wide(path);if(!wide)return -1;
    if(CreateDirectoryW(wide,NULL)){free(wide);return 0;}
    DWORD e=GetLastError();
    if(e==ERROR_ALREADY_EXISTS) {
        HANDLE h=CreateFileW(wide,FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
        free(wide);if(h==INVALID_HANDLE_VALUE){set_errno(GetLastError());return -1;}
        FILE_ATTRIBUTE_TAG_INFO info;BOOL ok=GetFileInformationByHandleEx(h,FileAttributeTagInfo,&info,sizeof info);CloseHandle(h);
        if(!ok){errno=EIO;return -1;}
        if(!(info.FileAttributes&FILE_ATTRIBUTE_DIRECTORY)||(info.FileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)){errno=EEXIST;return -1;}
        return 0;
    }
    free(wide);set_errno(e);return -1;
}
int gp_demo_storage_enumerate(const char *path,GPDemoDirectoryVisit visit,void *context) {
    if(!visit){errno=EINVAL;return -1;}
    wchar_t *wide=to_wide(path);if(!wide)return -1;
    size_t length=wcslen(wide);wchar_t *pattern=malloc((length+3)*sizeof *pattern);
    if(!pattern){free(wide);errno=ENOMEM;return -1;}
    memcpy(pattern,wide,length*sizeof *pattern);if(length&&pattern[length-1]!=L'/'&&pattern[length-1]!=L'\\')pattern[length++]=L'\\';
    pattern[length++]=L'*';pattern[length]=0;free(wide);
    WIN32_FIND_DATAW data;HANDLE find=FindFirstFileW(pattern,&data);free(pattern);
    if(find==INVALID_HANDLE_VALUE){DWORD e=GetLastError();if(e==ERROR_FILE_NOT_FOUND)return 0;set_errno(e);return -1;}
    int result=0;
    do {
        if(!wcscmp(data.cFileName,L".")||!wcscmp(data.cFileName,L".."))continue;
        char *name=to_utf8(data.cFileName);if(!name){result=-1;break;}
        int keep_going=visit(name,context);free(name);if(!keep_going)break;
    } while(FindNextFileW(find,&data));
    DWORD e=GetLastError();FindClose(find);
    if(result==0&&e!=ERROR_NO_MORE_FILES){set_errno(e);result=-1;}
    return result;
}
FILE *gp_demo_storage_fopen(const char *path,const char *mode) {
    wchar_t *wide=to_wide(path);if(!wide)return NULL;
    size_t n=strlen(mode);wchar_t *wmode=malloc((n+1)*sizeof *wmode);
    if(!wmode){free(wide);errno=ENOMEM;return NULL;}
    for(size_t i=0;i<n;i++)wmode[i]=(unsigned char)mode[i];wmode[n]=0;
    FILE *f=_wfopen(wide,wmode);free(wmode);free(wide);return f;
}
FILE *gp_demo_storage_open_exclusive(const char *path,const char *mode,int delete_on_close) {
    wchar_t *wide=to_wide(path);if(!wide)return NULL;
    size_t n=strlen(mode);wchar_t *wmode=malloc((n+1)*sizeof *wmode);
    if(!wmode){free(wide);errno=ENOMEM;return NULL;}
    for(size_t i=0;i<n;i++)wmode[i]=(unsigned char)mode[i];wmode[n]=0;
    int flags=_O_BINARY|_O_CREAT|_O_EXCL|_O_RDWR;
    if(delete_on_close)flags|=_O_TEMPORARY;
    int fd=_wopen(wide,flags,_S_IREAD|_S_IWRITE);free(wide);
    if(fd<0){free(wmode);return NULL;}
    FILE *f=_wfdopen(fd,wmode);free(wmode);
    if(!f){int saved=errno;_close(fd);errno=saved;return NULL;}return f;
}
FILE *gp_demo_storage_open_journal(const char *directory) {
    static LONG sequence;
    if(!directory||!directory[0]){errno=EINVAL;return NULL;}
    size_t length=strlen(directory);
    if(length>SIZE_MAX-80){errno=ENAMETOOLONG;return NULL;}
    char *path=malloc(length+80);if(!path){errno=ENOMEM;return NULL;}
    for(unsigned attempt=0;attempt<10000;attempt++){
        /* Extended-length Win32 paths do not translate forward slashes.
         * PID plus a process-local sequence avoids normal reuse; O_EXCL, not
         * the name, provides collision safety. Never open/truncate an existing
         * entry. O_TEMPORARY removes only the file created by this handle. */
        snprintf(path,length+80,"%s\\.session-%lu-%lu.tmp",directory,
            GetCurrentProcessId(),(unsigned long)(unsigned)InterlockedIncrement(&sequence));
        FILE *file=gp_demo_storage_open_exclusive(path,"w+b",1);
        int error=errno;
        if(file||error!=EEXIST){free(path);if(!file)errno=error;return file;}
    }
    free(path);errno=EEXIST;return NULL;
}
int gp_demo_storage_unlink(const char *path) {
    wchar_t *wide=to_wide(path);if(!wide)return -1;int r=_wunlink(wide);free(wide);return r;
}
int gp_demo_storage_flush(FILE *file) {
    if(!file){errno=EINVAL;return -1;}int fd=_fileno(file);if(fd<0)return -1;intptr_t raw=_get_osfhandle(fd);
    if(raw==-1)return -1;if(!FlushFileBuffers((HANDLE)raw)){set_errno(GetLastError());return -1;}return 0;
}
int gp_demo_storage_truncate(FILE *file,unsigned long long length) {
    if(!file){errno=EINVAL;return -1;}int fd=_fileno(file);if(fd<0)return -1;
    errno_t e=_chsize_s(fd,length);if(e){errno=(int)e;return -1;}return 0;
}
int gp_demo_storage_publish(const char *source,const char *target) {
    wchar_t *from=to_wide(source);if(!from)return -1;wchar_t *to=to_wide(target);if(!to){free(from);return -1;}
    /* Both names are in the same private demos directory. With no copy or
     * replace flags this is a same-volume atomic rename that fails on collision. */
    BOOL ok=MoveFileExW(from,to,0);DWORD e=ok?ERROR_SUCCESS:GetLastError();free(from);free(to);
    if(!ok){set_errno(e);return -1;}return 0;
}
int gp_demo_storage_localtime(time_t value,struct tm *out) {
    if(!out){errno=EINVAL;return -1;}if(localtime_s(out,&value)){errno=EINVAL;return -1;}return 0;
}
#endif
