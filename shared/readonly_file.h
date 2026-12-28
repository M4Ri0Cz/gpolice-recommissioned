/* Shared immutable audio mapping: Windows UTF-8/Win32 and original POSIX paths. */
#ifndef GP_READONLY_FILE_H
#define GP_READONLY_FILE_H
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#ifdef __cplusplus
// Windows legacy memory-model macros must not erase C++ geometry identifiers.
#undef near
#undef far
#endif
#include <stdlib.h>
#else
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#endif
#include <errno.h>
#include <string.h>
/* Paths are host UTF-8 strings supplied by native asset resolution. */
#ifdef _WIN32
static inline wchar_t *gp_readonly_wide_path(const char *path) {
    if(!path||!*path)return NULL;
    int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,NULL,0);
    if(count<=0)return NULL;
    wchar_t *wide=(wchar_t *)malloc((size_t)count*sizeof *wide);
    if(!wide)return NULL;
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,wide,count)){free(wide);return NULL;}
    return wide;
}
#endif
static inline FILE *gp_readonly_stream(const char *path) {
#ifdef _WIN32
    wchar_t *wide=gp_readonly_wide_path(path);if(!wide)return NULL;
    FILE *f=_wfopen(wide,L"rb");free(wide);return f;
#else
    return fopen(path,"rb");
#endif
}

typedef struct gp_readonly_file { const unsigned char *data; size_t size; } gp_readonly_file;
static inline void gp_readonly_close(gp_readonly_file *f) {
#ifdef _WIN32
    if(f->data)UnmapViewOfFile(f->data);
#else
    if(f->data)munmap((void *)f->data,f->size);
#endif
    f->data=NULL;f->size=0;
}
static inline int gp_readonly_open_bounded(gp_readonly_file *out,const char *path,size_t limit) {
#ifdef _WIN32
    if(!out||!path||!*path)return 0;
    wchar_t *wide=gp_readonly_wide_path(path);if(!wide)return 0;
    HANDLE file=CreateFileW(wide,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    free(wide);if(file==INVALID_HANDLE_VALUE)return 0;
    LARGE_INTEGER size;
    if(GetFileType(file)!=FILE_TYPE_DISK||!GetFileSizeEx(file,&size)||size.QuadPart<=0||
       (uint64_t)size.QuadPart>limit){CloseHandle(file);return 0;}
    HANDLE mapping=CreateFileMappingW(file,NULL,PAGE_READONLY,0,0,NULL);
    CloseHandle(file);if(!mapping)return 0;
    const unsigned char *data=(const unsigned char *)MapViewOfFile(mapping,FILE_MAP_READ,0,0,0);
    CloseHandle(mapping);if(!data)return 0;
    gp_readonly_close(out);out->data=data;out->size=(size_t)size.QuadPart;return 1;
#else
    int fd=open(path,O_RDONLY);if(fd<0)return 0;
    struct stat s;
    if(fstat(fd,&s)||!S_ISREG(s.st_mode)||s.st_size<=0||(uintmax_t)s.st_size>limit){
        close(fd);return 0;
    }
    size_t size=(size_t)s.st_size;
    void *p=mmap(NULL,size,PROT_READ,MAP_SHARED,fd,0);int saved=errno;close(fd);errno=saved;
    if(p==MAP_FAILED)return 0;
    gp_readonly_close(out);out->data=(const unsigned char *)p;out->size=size;return 1;
#endif
}
static inline int gp_readonly_open(gp_readonly_file *out,const char *path) {
    return gp_readonly_open_bounded(out,path,SIZE_MAX);
}
static inline uint16_t gp_readonly_le16(const unsigned char *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static inline uint32_t gp_readonly_le32(const unsigned char *p){return (uint32_t)gp_readonly_le16(p)|(uint32_t)gp_readonly_le16(p+2)<<16;}
static inline int16_t gp_readonly_sample(const unsigned char *p){
    uint16_t bits=gp_readonly_le16(p);int16_t sample;memcpy(&sample,&bits,sizeof sample);return sample;
}
#ifdef __cplusplus
#include <filesystem>
namespace gp {
class ReadonlyFile {
    gp_readonly_file file_{};
public:
    ReadonlyFile()=default;
    ~ReadonlyFile(){gp_readonly_close(&file_);}
    ReadonlyFile(const ReadonlyFile&)=delete;
    ReadonlyFile& operator=(const ReadonlyFile&)=delete;
    ReadonlyFile(ReadonlyFile&& other) noexcept : file_(other.file_) {other.file_={};}
    ReadonlyFile& operator=(ReadonlyFile&& other) noexcept {
        if(this!=&other){gp_readonly_close(&file_);file_=other.file_;other.file_={};}return *this;
    }
    bool open(const char *path){return gp_readonly_open(&file_,path)!=0;}
    bool open(const std::filesystem::path& path){
        if(path.native().find(std::filesystem::path::value_type(0))!=path.native().npos)return false;
        return open(path.u8string().c_str());
    }
    const unsigned char *data() const{return file_.data;}
    size_t size() const{return file_.size;}
};
}
#endif
#endif
