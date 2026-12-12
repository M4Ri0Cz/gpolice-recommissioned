#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "config_store.h"
#ifdef _WIN32
#include "config_store_windows.inc"
#else
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#define LIMIT (1024u*1024u)
static int fail(char *error,size_t size,const char *format,...) {
    va_list args;va_start(args,format);if(size)vsnprintf(error,size,format,args);va_end(args);return -1;
}
static int same_file(const char *path,const struct stat *before,const char *text,size_t length) {
    int fd=open(path,O_RDONLY|O_NOFOLLOW);if(fd<0)return 0;
    struct stat st;int same=!fstat(fd,&st)&&st.st_dev==before->st_dev&&st.st_ino==before->st_ino&&st.st_size==(off_t)length;
    char block[4096];size_t done=0;
    while(same&&done<length) {
        size_t wanted=length-done;if(wanted>sizeof block)wanted=sizeof block;
        ssize_t n=read(fd,block,wanted);
        if(n<0&&errno==EINTR)continue;
        if(n<=0||memcmp(block,text+done,(size_t)n)){same=0;break;}done+=(size_t)n;
    }
    close(fd);return same;
}
static char *trim(char *s) {
    while(isspace((unsigned char)*s))++s;
    char *end=s+strlen(s);while(end>s&&isspace((unsigned char)end[-1]))*--end=0;return s;
}
static int render(FILE *file,const char *original,size_t length,const GPConfigChange *changes,size_t count) {
    unsigned char seen[GP_CONFIG_MAX_OPTIONS]={0};char section[80]="";
    size_t offset=0;int last_newline=length&&original[length-1]=='\n';
    while(offset<length) {
        const char *line=original+offset,*end=memchr(line,'\n',length-offset);
        size_t n=end?(size_t)(end-line)+1:length-offset;
        char copy[512];if(n>=sizeof copy)return -1;memcpy(copy,line,n);copy[n]=0;
        char *p=copy;if(!offset&&!strncmp(p,"\xef\xbb\xbf",3))p+=3;p=trim(p);
        char *comment=strpbrk(p,";#");if(comment)*comment=0;
        int changed=0;
        if(*p=='[') {
            char *close=strchr(p,']');if(close){*close=0;snprintf(section,sizeof section,"%s",trim(p+1));}
        } else if(*p&&*p!=';'&&*p!='#') {
            char *eq=strchr(p,'=');if(eq){*eq=0;char *key=trim(p);
                for(size_t i=0;i<count;++i)if(!strcasecmp(section,changes[i].section)&&!strcasecmp(key,changes[i].key)) {
                    const char *start=line+(eq+1-copy);
                    while(start<line+n&&(*start==' '||*start=='\t'))++start;
                    const char *stop=start;
                    while(stop<line+n&&*stop!=';'&&*stop!='#'&&*stop!='\r'&&*stop!='\n')++stop;
                    while(stop>start&&(stop[-1]==' '||stop[-1]=='\t'))--stop;
                    if(fwrite(line,1,(size_t)(start-line),file)!=(size_t)(start-line)||
                       fputs(changes[i].value,file)==EOF||
                       fwrite(stop,1,n-(size_t)(stop-line),file)!=n-(size_t)(stop-line))return -1;
                    seen[i]=1;changed=1;break;
                }
            }
        }
        if(!changed&&fwrite(line,1,n,file)!=n)return -1;
        offset+=n;
    }
    /* Missing keys are legal because defaults supply them. Add explicit keys
     * without moving/reformatting any existing user's section or comment. */
    for(size_t i=0;i<count;++i)if(!seen[i]) {
        if(!last_newline){if(fputc('\n',file)==EOF)return -1;last_newline=1;}
        if(fprintf(file,"\n[%s]\n%s = %s\n",changes[i].section,changes[i].key,changes[i].value)<0)return -1;
    }
    return 0;
}
int gp_config_store_checked(const char *path,const GPConfig *expected,const GPConfigChange *changes,size_t count,
                    GPConfig *out,GPConfigCheck check,char *error,size_t size) {
    if(count>GP_CONFIG_MAX_OPTIONS)return fail(error,size,"too many configuration changes");
    int fd=open(path,O_RDONLY|O_NOFOLLOW);if(fd<0)return fail(error,size,"cannot open native INI: %s",strerror(errno));
    int result=-1,tempfd=-1;char *text=NULL,*temporary=NULL;FILE *stream=NULL;struct stat before;
    if(flock(fd,LOCK_EX|LOCK_NB)){fail(error,size,"native INI is being edited; try again");goto done;}
    if(fstat(fd,&before)||!S_ISREG(before.st_mode)||before.st_size<0||(uintmax_t)before.st_size>LIMIT) {
        fail(error,size,"native INI is not a readable regular file within 1 MiB");goto done;
    }
    size_t length=(size_t)before.st_size;text=malloc(length+1);if(!text){fail(error,size,"cannot allocate INI buffer");goto done;}
    size_t read_count=0;
    while(read_count<length) {
        ssize_t n=read(fd,text+read_count,length-read_count);if(n<0&&errno==EINTR)continue;
        if(n<=0){fail(error,size,"native INI changed during read");goto done;}read_count+=(size_t)n;
    }
    text[length]=0;if(memchr(text,0,length)){fail(error,size,"native INI contains a NUL byte");goto done;}
    GPConfig next;
    if(gp_config_read(&next,path,error,size))goto done;
    if(!same_file(path,&before,text,length)){fail(error,size,"native INI changed during read");goto done;}
    for(size_t i=0;i<count;++i) {
        for(size_t j=0;j<i;++j)if(!strcasecmp(changes[i].section,changes[j].section)&&!strcasecmp(changes[i].key,changes[j].key)) {
            fail(error,size,"duplicate configuration update");goto done;
        }
        const char *current=gp_config_string(&next,changes[i].section,changes[i].key);
        const char *old=expected?gp_config_string(expected,changes[i].section,changes[i].key):current;
        if(!current||!old){fail(error,size,"unknown configuration update");goto done;}
        if(strcmp(current,old)){fail(error,size,"[%s] %s changed outside the menu; reopen before saving",changes[i].section,changes[i].key);goto done;}
        if(gp_config_set(&next,changes[i].section,changes[i].key,changes[i].value,error,size))goto done;
    }
    gp_config_resolve(&next);
    if(check && !check(&next,error,size))goto done;
    if(!count){*out=next;result=0;goto done;}
    size_t path_length=strlen(path);temporary=malloc(path_length+24);
    if(!temporary){fail(error,size,"cannot allocate INI path");goto done;}
    snprintf(temporary,path_length+24,"%s.native-XXXXXX",path);
    tempfd=mkstemp(temporary);if(tempfd<0){fail(error,size,"cannot create INI candidate: %s",strerror(errno));goto done;}
    if(fchmod(tempfd,before.st_mode&0777)){fail(error,size,"cannot preserve INI permissions");goto done;}
    stream=fdopen(tempfd,"w");if(!stream){fail(error,size,"cannot open INI candidate");goto done;}tempfd=-1;
    if(render(stream,text,length,changes,count)||fflush(stream)||fsync(fileno(stream))) {
        fail(error,size,"cannot write native INI candidate: %s",strerror(errno));goto done;
    }
    if(fclose(stream)){stream=NULL;fail(error,size,"cannot close native INI candidate");goto done;}stream=NULL;
    GPConfig verified;if(gp_config_read(&verified,temporary,error,size))goto done;
    /* Values are C strings. Editing a long value to a short one leaves irrelevant
     * bytes beyond its terminator; a fresh parse need not reproduce those bytes. */
    for(size_t i=0;i<GP_CONFIG_MAX_OPTIONS;i++)if(strcmp(next.values[i],verified.values[i])) {
        fail(error,size,"INI candidate verification mismatch");goto done;
    }
    if(!same_file(path,&before,text,length)){fail(error,size,"native INI changed before save; reopen the menu");goto done;}
    if(rename(temporary,path)){fail(error,size,"cannot replace native INI: %s",strerror(errno));goto done;}
    /* The file data is durable before rename. Sync its directory too. */
    char *slash=strrchr(temporary,'/');if(slash)*slash=0;else strcpy(temporary,".");
    int directory=open(temporary,O_RDONLY|O_DIRECTORY);if(directory>=0){if(fsync(directory))fprintf(stderr,"[config] INI saved; directory sync failed: %s\n",strerror(errno));close(directory);}
    free(temporary);temporary=NULL;*out=verified;if(size)*error=0;result=0;
done:
    if(stream)fclose(stream);
    if(tempfd>=0)close(tempfd);
    if(temporary){unlink(temporary);free(temporary);}free(text);close(fd);return result;
}
int gp_config_store(const char *path,const GPConfig *expected,const GPConfigChange *changes,size_t count,
                    GPConfig *out,char *error,size_t size) {
    return gp_config_store_checked(path,expected,changes,count,out,NULL,error,size);
}
#endif
