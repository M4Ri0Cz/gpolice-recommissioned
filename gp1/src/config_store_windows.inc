/* Windows implementation of the existing comment-preserving config store.
 * File operations are relative to an opened, non-reparse parent directory. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winternl.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <wchar.h>

#define LIMIT (1024u*1024u)
#define OBJ_CASE_INSENSITIVE 0x00000040L
#ifndef FILE_OPEN_REPARSE_POINT
#define FILE_OPEN_REPARSE_POINT 0x00200000
#endif

typedef struct {HANDLE parent,target,lock_file;OVERLAPPED lock;wchar_t *leaf,*lock_leaf,*parent_path;DWORD volume;DWORD index_high,index_low;} ConfigPath;
static int fail(char *error,size_t size,const char *format,...) {
    va_list args;va_start(args,format);if(size)vsnprintf(error,size,format,args);va_end(args);return -1;
}
static void set_errno(DWORD e){switch(e){case ERROR_FILE_NOT_FOUND:case ERROR_PATH_NOT_FOUND:errno=ENOENT;break;case ERROR_ACCESS_DENIED:case ERROR_SHARING_VIOLATION:errno=EACCES;break;case ERROR_FILE_EXISTS:case ERROR_ALREADY_EXISTS:errno=EEXIST;break;case ERROR_INVALID_NAME:errno=EINVAL;break;case ERROR_FILENAME_EXCED_RANGE:errno=ENAMETOOLONG;break;default:errno=EIO;break;}}
static wchar_t *wide(const char *text){int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,NULL,0);if(!n){errno=EINVAL;return NULL;}wchar_t *w=malloc((size_t)n*sizeof *w);if(!w){errno=ENOMEM;return NULL;}if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,w,n)){free(w);errno=EINVAL;return NULL;}return w;}
static HANDLE open_relative(const ConfigPath *p,const wchar_t *leaf,ACCESS_MASK access,ULONG disposition);
static int config_path_open(ConfigPath *p,const char *path,char *error,size_t size){
    memset(p,0,sizeof *p);p->parent=p->target=p->lock_file=INVALID_HANDLE_VALUE;
    wchar_t *full=wide(path);if(!full)return fail(error,size,"invalid UTF-8 INI path");
    DWORD needed=GetFullPathNameW(full,0,NULL,NULL);if(!needed){DWORD e=GetLastError();free(full);set_errno(e);return fail(error,size,"cannot resolve native INI path: %s",strerror(errno));}
    wchar_t *absolute=malloc(((size_t)needed+1)*sizeof *absolute);if(!absolute){free(full);return fail(error,size,"cannot allocate INI path");}
    DWORD count=GetFullPathNameW(full,needed+1,absolute,NULL);free(full);if(!count||count>needed){free(absolute);return fail(error,size,"cannot resolve native INI path");}
    wchar_t *slash=wcsrchr(absolute,L'\\'),*other=wcsrchr(absolute,L'/');if(!slash||(other&&other>slash))slash=other;
    if(!slash||!slash[1]){free(absolute);return fail(error,size,"native INI path has no file name");}
    p->leaf=_wcsdup(slash+1);if(!p->leaf){free(absolute);return fail(error,size,"cannot allocate INI name");}
    if(slash==absolute+2&&absolute[1]==L':')slash[1]=0;else if(slash==absolute)slash[1]=0;else *slash=0;
    p->parent_path=absolute;
    p->parent=CreateFileW(p->parent_path,FILE_LIST_DIRECTORY|FILE_ADD_FILE|FILE_READ_ATTRIBUTES|SYNCHRONIZE,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(p->parent==INVALID_HANDLE_VALUE){DWORD e=GetLastError();set_errno(e);return fail(error,size,"cannot open INI directory: %s",strerror(errno));}
    FILE_ATTRIBUTE_TAG_INFO tag;if(!GetFileInformationByHandleEx(p->parent,FileAttributeTagInfo,&tag,sizeof tag)||
        !(tag.FileAttributes&FILE_ATTRIBUTE_DIRECTORY)||(tag.FileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))
        return fail(error,size,"INI parent is not a plain directory");
    DWORD final_n=GetFinalPathNameByHandleW(p->parent,NULL,0,FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
    if(!final_n)return fail(error,size,"cannot resolve opened INI directory identity");
    wchar_t *final_path=malloc(((size_t)final_n+1)*sizeof *final_path);if(!final_path)return fail(error,size,"cannot allocate canonical INI directory");
    DWORD final_count=GetFinalPathNameByHandleW(p->parent,final_path,final_n+1,FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
    if(!final_count||final_count>final_n){free(final_path);return fail(error,size,"cannot resolve opened INI directory identity");}
    free(p->parent_path);p->parent_path=final_path;
    UNICODE_STRING name={(USHORT)(wcslen(p->leaf)*sizeof(wchar_t)),(USHORT)(wcslen(p->leaf)*sizeof(wchar_t)),p->leaf};
    OBJECT_ATTRIBUTES oa;InitializeObjectAttributes(&oa,&name,OBJ_CASE_INSENSITIVE,p->parent,NULL);IO_STATUS_BLOCK iosb;
    NTSTATUS status=NtCreateFile(&p->target,GENERIC_READ|GENERIC_WRITE|DELETE|FILE_READ_ATTRIBUTES|SYNCHRONIZE,&oa,&iosb,NULL,
        FILE_ATTRIBUTE_NORMAL,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,FILE_OPEN,
        FILE_SYNCHRONOUS_IO_NONALERT|FILE_OPEN_REPARSE_POINT,NULL,0);
    if(status<0){set_errno(RtlNtStatusToDosError(status));return fail(error,size,"cannot open native INI: %s",strerror(errno));}
    FILE_ATTRIBUTE_TAG_INFO target_tag;BY_HANDLE_FILE_INFORMATION info;
    if(!GetFileInformationByHandleEx(p->target,FileAttributeTagInfo,&target_tag,sizeof target_tag)||
       (target_tag.FileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))||!GetFileInformationByHandle(p->target,&info))
        return fail(error,size,"native INI is not a regular non-reparse file");
    p->volume=info.dwVolumeSerialNumber;p->index_high=info.nFileIndexHigh;p->index_low=info.nFileIndexLow;
    size_t leaf_n=wcslen(p->leaf),suffix_n=5;p->lock_leaf=malloc((leaf_n+suffix_n+1)*sizeof *p->lock_leaf);if(!p->lock_leaf)return fail(error,size,"cannot allocate config lock name");
    memcpy(p->lock_leaf,p->leaf,leaf_n*sizeof *p->lock_leaf);memcpy(p->lock_leaf+leaf_n,L".lock",(suffix_n+1)*sizeof *p->lock_leaf);
    p->lock_file=open_relative(p,p->lock_leaf,GENERIC_READ|GENERIC_WRITE|FILE_READ_ATTRIBUTES,FILE_OPEN_IF);if(p->lock_file==INVALID_HANDLE_VALUE)return fail(error,size,"cannot open native INI lock file: %s",strerror(errno));
    FILE_ATTRIBUTE_TAG_INFO lock_tag;if(!GetFileInformationByHandleEx(p->lock_file,FileAttributeTagInfo,&lock_tag,sizeof lock_tag)||
        (lock_tag.FileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return fail(error,size,"native INI lock path is not a regular file");
    return 0;
}
static void config_path_close(ConfigPath *p){if(p->lock_file!=INVALID_HANDLE_VALUE)CloseHandle(p->lock_file);if(p->target!=INVALID_HANDLE_VALUE)CloseHandle(p->target);if(p->parent!=INVALID_HANDLE_VALUE)CloseHandle(p->parent);free(p->leaf);free(p->lock_leaf);free(p->parent_path);memset(p,0,sizeof *p);p->target=p->parent=p->lock_file=INVALID_HANDLE_VALUE;}
static int same_identity(HANDLE h,const ConfigPath *p){BY_HANDLE_FILE_INFORMATION i;if(!GetFileInformationByHandle(h,&i))return 0;return i.dwVolumeSerialNumber==p->volume&&i.nFileIndexHigh==p->index_high&&i.nFileIndexLow==p->index_low;}
static HANDLE open_relative(const ConfigPath *p,const wchar_t *leaf,ACCESS_MASK access,ULONG disposition){
    UNICODE_STRING name={(USHORT)(wcslen(leaf)*sizeof(wchar_t)),(USHORT)(wcslen(leaf)*sizeof(wchar_t)),(PWSTR)leaf};
    OBJECT_ATTRIBUTES oa;InitializeObjectAttributes(&oa,&name,OBJ_CASE_INSENSITIVE,p->parent,NULL);IO_STATUS_BLOCK iosb;HANDLE h=INVALID_HANDLE_VALUE;
    NTSTATUS status=NtCreateFile(&h,access|SYNCHRONIZE,&oa,&iosb,NULL,FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,disposition,FILE_SYNCHRONOUS_IO_NONALERT|FILE_OPEN_REPARSE_POINT,NULL,0);
    if(status<0){set_errno(RtlNtStatusToDosError(status));return INVALID_HANDLE_VALUE;}return h;
}
static int read_handle(HANDLE h,char *text,size_t length,size_t start){LARGE_INTEGER position;position.QuadPart=(LONGLONG)start;if(!SetFilePointerEx(h,position,NULL,FILE_BEGIN))return 0;size_t offset=0;while(offset<length){DWORD amount=0,ask=(DWORD)((length-offset)>MAXDWORD?MAXDWORD:length-offset);if(!ReadFile(h,text+offset,ask,&amount,NULL)||!amount)return 0;offset+=amount;}return 1;}
static int same_file(const ConfigPath *p,const char *text,size_t length){
    HANDLE current=open_relative(p,p->leaf,GENERIC_READ|FILE_READ_ATTRIBUTES,FILE_OPEN);if(current==INVALID_HANDLE_VALUE)return 0;
    FILE_ATTRIBUTE_TAG_INFO tag;LARGE_INTEGER n;int same=same_identity(current,p)&&GetFileInformationByHandleEx(current,FileAttributeTagInfo,&tag,sizeof tag)&&
        !(tag.FileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&GetFileSizeEx(current,&n)&&n.QuadPart==(LONGLONG)length;
    CloseHandle(current);if(!same)return 0;
    char block[4096];size_t done=0;while(done<length){size_t ask=length-done;if(ask>sizeof block)ask=sizeof block;if(!read_handle(p->target,block,ask,done)||memcmp(block,text+done,ask))return 0;done+=ask;}
    return 1;
}
static char *trim(char *s){while(isspace((unsigned char)*s))s++;char *end=s+strlen(s);while(end>s&&isspace((unsigned char)end[-1]))*--end=0;return s;}
static int render(FILE *file,const char *original,size_t length,const GPConfigChange *changes,size_t count){
    unsigned char seen[GP_CONFIG_MAX_OPTIONS]={0};char section[80]="";size_t offset=0;int last_newline=length&&original[length-1]=='\n';
    while(offset<length){const char *line=original+offset,*end=memchr(line,'\n',length-offset);size_t n=end?(size_t)(end-line)+1:length-offset;char copy[512];if(n>=sizeof copy)return -1;memcpy(copy,line,n);copy[n]=0;char *p=copy;if(!offset&&!strncmp(p,"\xef\xbb\xbf",3))p+=3;p=trim(p);char *comment=strpbrk(p,";#");if(comment)*comment=0;int changed=0;
        if(*p=='['){char *close=strchr(p,']');if(close){*close=0;snprintf(section,sizeof section,"%s",trim(p+1));}}
        else if(*p&&*p!=';'&&*p!='#'){char *eq=strchr(p,'=');if(eq){*eq=0;char *key=trim(p);for(size_t i=0;i<count;++i)if(!strcasecmp(section,changes[i].section)&&!strcasecmp(key,changes[i].key)){const char *start=line+(eq+1-copy);while(start<line+n&&(*start==' '||*start=='\t'))start++;const char *stop=start;while(stop<line+n&&*stop!=';'&&*stop!='#'&&*stop!='\r'&&*stop!='\n')stop++;while(stop>start&&(stop[-1]==' '||stop[-1]=='\t'))stop--;if(fwrite(line,1,(size_t)(start-line),file)!=(size_t)(start-line)||fputs(changes[i].value,file)==EOF||fwrite(stop,1,n-(size_t)(stop-line),file)!=n-(size_t)(stop-line))return -1;seen[i]=1;changed=1;break;}}}
        if(!changed&&fwrite(line,1,n,file)!=n)return -1;offset+=n;
    }
    for(size_t i=0;i<count;++i)if(!seen[i]){if(!last_newline){if(fputc('\n',file)==EOF)return -1;last_newline=1;}if(fprintf(file,"\n[%s]\n%s = %s\n",changes[i].section,changes[i].key,changes[i].value)<0)return -1;}return 0;
}
static int delete_on_close(HANDLE h){FILE_DISPOSITION_INFO disposition={TRUE};return SetFileInformationByHandle(h,FileDispositionInfo,&disposition,sizeof disposition)?0:-1;}
#ifdef GP_CONFIG_STORE_TEST_HOOKS
static unsigned injected_failure;
void gp_config_store_test_fail(unsigned point){injected_failure=point;}
#endif

int gp_config_store_checked(const char *path,const GPConfig *expected,const GPConfigChange *changes,size_t count,GPConfig *out,GPConfigCheck check,char *error,size_t size){
    if(!path||!out||(!changes&&count))return fail(error,size,"invalid configuration update");
    if(count>GP_CONFIG_MAX_OPTIONS)return fail(error,size,"too many configuration changes");
    ConfigPath p;if(config_path_open(&p,path,error,size)){config_path_close(&p);return -1;}
    int result=-1,locked=0,temp_marked=0;char *text=NULL;FILE *stream=NULL;HANDLE candidate=INVALID_HANDLE_VALUE,rename_handle=INVALID_HANDLE_VALUE;wchar_t temp_name[96]={0};
    OVERLAPPED ov={0};p.lock=ov;
    if(!LockFileEx(p.lock_file,LOCKFILE_EXCLUSIVE_LOCK|LOCKFILE_FAIL_IMMEDIATELY,0,1,0,&p.lock)){set_errno(GetLastError());fail(error,size,"native INI is being edited; try again");goto done;}locked=1;
    LARGE_INTEGER size_now;if(!GetFileSizeEx(p.target,&size_now)||size_now.QuadPart<0||(uint64_t)size_now.QuadPart>LIMIT){fail(error,size,"native INI is not a readable regular file within 1 MiB");goto done;}
    size_t length=(size_t)size_now.QuadPart;text=malloc(length+1);if(!text){fail(error,size,"cannot allocate INI buffer");goto done;}
    if(!read_handle(p.target,text,length,0)){fail(error,size,"native INI changed during read");goto done;}text[length]=0;if(memchr(text,0,length)){fail(error,size,"native INI contains a NUL byte");goto done;}
    LARGE_INTEGER start={0};if(!SetFilePointerEx(p.target,start,NULL,FILE_BEGIN)){fail(error,size,"cannot seek locked INI handle");goto done;}
    HANDLE parse_handle=NULL;if(!DuplicateHandle(GetCurrentProcess(),p.target,GetCurrentProcess(),&parse_handle,GENERIC_READ,FALSE,0)){fail(error,size,"cannot duplicate locked INI handle");goto done;}
    intptr_t parse_fd=_open_osfhandle((intptr_t)parse_handle,_O_BINARY|_O_RDONLY);if(parse_fd==-1){CloseHandle(parse_handle);fail(error,size,"cannot open locked INI stream");goto done;}
    FILE *parse_stream=_fdopen((int)parse_fd,"rb");if(!parse_stream){_close((int)parse_fd);fail(error,size,"cannot open locked INI stream");goto done;}
    GPConfig next;int parse_result=gp_config_read_stream(&next,parse_stream,path,error,size);fclose(parse_stream);if(parse_result)goto done;
    if(!same_file(&p,text,length)){fail(error,size,"native INI changed during read");goto done;}
    for(size_t i=0;i<count;++i){for(size_t j=0;j<i;++j)if(!strcasecmp(changes[i].section,changes[j].section)&&!strcasecmp(changes[i].key,changes[j].key)){fail(error,size,"duplicate configuration update");goto done;}
        const char *current=gp_config_string(&next,changes[i].section,changes[i].key),*old=expected?gp_config_string(expected,changes[i].section,changes[i].key):current;
        if(!current||!old){fail(error,size,"unknown configuration update");goto done;}if(strcmp(current,old)){fail(error,size,"[%s] %s changed outside the menu; reopen before saving",changes[i].section,changes[i].key);goto done;}
        if(gp_config_set(&next,changes[i].section,changes[i].key,changes[i].value,error,size))goto done;}
    gp_config_resolve(&next);if(check&&!check(&next,error,size))goto done;if(!count){*out=next;result=0;goto done;}
    for(unsigned serial=0;serial<128;serial++){_snwprintf(temp_name,96,L".native-%08lx-%08lx-%04u.tmp",GetCurrentProcessId(),GetTickCount(),serial);temp_name[95]=0;candidate=open_relative(&p,temp_name,GENERIC_READ|GENERIC_WRITE|DELETE|WRITE_DAC|FILE_READ_ATTRIBUTES,FILE_CREATE);if(candidate!=INVALID_HANDLE_VALUE)break;if(errno!=EEXIST)break;}
    if(candidate==INVALID_HANDLE_VALUE){fail(error,size,"cannot create INI candidate: %s",strerror(errno));goto done;}temp_marked=1;
    if(!DuplicateHandle(GetCurrentProcess(),candidate,GetCurrentProcess(),&rename_handle,GENERIC_READ|DELETE|FILE_READ_ATTRIBUTES|SYNCHRONIZE,FALSE,0)){fail(error,size,"cannot retain INI candidate handle");goto done;}
    intptr_t raw=_open_osfhandle((intptr_t)candidate,_O_BINARY|_O_RDWR);if(raw==-1){fail(error,size,"cannot open INI candidate stream");goto done;}stream=_fdopen((int)raw,"w+b");if(!stream){_close((int)raw);candidate=INVALID_HANDLE_VALUE;fail(error,size,"cannot open INI candidate stream");goto done;}candidate=INVALID_HANDLE_VALUE;
    /* The CRT owns the candidate handle while writing; duplicate its native
     * handle for the root-relative rename before closing the stream. */
    HANDLE stream_handle=(HANDLE)_get_osfhandle(_fileno(stream));
    if(render(stream,text,length,changes,count)){fail(error,size,"cannot write native INI candidate");goto done;}
#ifdef GP_CONFIG_STORE_TEST_HOOKS
    if(injected_failure==1){injected_failure=0;fail(error,size,"injected candidate write failure");goto done;}
#endif
    if(fflush(stream)){fail(error,size,"cannot write native INI candidate");goto done;}
#ifdef GP_CONFIG_STORE_TEST_HOOKS
    if(injected_failure==2){injected_failure=0;fail(error,size,"injected candidate flush failure");goto done;}
#endif
    if(!FlushFileBuffers(stream_handle)){fail(error,size,"cannot flush native INI candidate");goto done;}
    if(fclose(stream)){stream=NULL;fail(error,size,"cannot close native INI candidate");goto done;}stream=NULL;
    LARGE_INTEGER candidate_start={0};if(!SetFilePointerEx(rename_handle,candidate_start,NULL,FILE_BEGIN)){fail(error,size,"cannot seek INI candidate for verification");goto done;}
    HANDLE candidate_parse=NULL;if(!DuplicateHandle(GetCurrentProcess(),rename_handle,GetCurrentProcess(),&candidate_parse,GENERIC_READ,FALSE,0)){fail(error,size,"cannot duplicate INI candidate for verification");goto done;}
    intptr_t candidate_fd=_open_osfhandle((intptr_t)candidate_parse,_O_BINARY|_O_RDONLY);if(candidate_fd==-1){CloseHandle(candidate_parse);fail(error,size,"cannot open INI candidate parser");goto done;}
    FILE *candidate_stream=_fdopen((int)candidate_fd,"rb");if(!candidate_stream){_close((int)candidate_fd);fail(error,size,"cannot open INI candidate parser");goto done;}
    GPConfig verified;int candidate_parse_result=gp_config_read_stream(&verified,candidate_stream,"candidate INI",error,size);fclose(candidate_stream);if(candidate_parse_result)goto done;
    for(size_t i=0;i<GP_CONFIG_MAX_OPTIONS;i++)if(strcmp(next.values[i],verified.values[i])){fail(error,size,"INI candidate verification mismatch");goto done;}
    if(!same_file(&p,text,length)){fail(error,size,"native INI changed before save; reopen the menu");goto done;}
#ifdef GP_CONFIG_STORE_TEST_HOOKS
    if(injected_failure==3){injected_failure=0;fail(error,size,"injected publication failure");goto done;}
#endif
    CloseHandle(p.target);p.target=INVALID_HANDLE_VALUE;
    size_t name_chars=wcslen(p.leaf),rename_bytes=sizeof(FILE_RENAME_INFO)+name_chars*sizeof(wchar_t);
    FILE_RENAME_INFO *rename=calloc(1,rename_bytes);if(!rename){fail(error,size,"cannot allocate atomic rename request");goto done;}
    rename->ReplaceIfExists=TRUE;rename->RootDirectory=p.parent;rename->FileNameLength=(DWORD)(name_chars*sizeof(wchar_t));memcpy(rename->FileName,p.leaf,name_chars*sizeof(wchar_t));
    IO_STATUS_BLOCK rename_status;memset(&rename_status,0,sizeof rename_status);
    NTSTATUS rename_result=NtSetInformationFile(rename_handle,&rename_status,rename,(ULONG)rename_bytes,FileRenameInformation);free(rename);
    if(rename_result<0){DWORD e=RtlNtStatusToDosError(rename_result);set_errno(e);fail(error,size,"cannot atomically replace native INI (Win32 %lu): %s",e,strerror(errno));goto done;}temp_marked=0;
    if(!FlushFileBuffers(p.parent))fprintf(stderr,"[config] INI saved; Windows directory durability flush is unavailable (error %lu)\n",GetLastError());
    *out=verified;if(size)*error=0;result=0;
done:
    if(stream)fclose(stream);
    if(rename_handle!=INVALID_HANDLE_VALUE){if(temp_marked)delete_on_close(rename_handle);CloseHandle(rename_handle);}
    else if(temp_marked&&p.parent!=INVALID_HANDLE_VALUE){HANDLE cleanup=open_relative(&p,temp_name,DELETE|FILE_READ_ATTRIBUTES,FILE_OPEN);if(cleanup!=INVALID_HANDLE_VALUE){delete_on_close(cleanup);CloseHandle(cleanup);}}
    if(candidate!=INVALID_HANDLE_VALUE){if(temp_marked)delete_on_close(candidate);CloseHandle(candidate);}
    if(locked)UnlockFileEx(p.lock_file,0,1,0,&p.lock);
    free(text);config_path_close(&p);return result;
}
int gp_config_store(const char *path,const GPConfig *expected,const GPConfigChange *changes,size_t count,GPConfig *out,char *error,size_t size){return gp_config_store_checked(path,expected,changes,count,out,NULL,error,size);}
