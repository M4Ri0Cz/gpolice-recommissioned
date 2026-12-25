/* Linux native crash diagnostics, shared by the two games. The startup probe
 * runs before handlers are installed. Incident probes use only fixed storage,
 * time/identity calls and bounded reads from the kernel's proc filesystem. */
#ifndef GP_CRASH_HOST_H
#define GP_CRASH_HOST_H
#include <errno.h>
#include <fcntl.h>
#include <link.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/syscall.h>
#include <sys/utsname.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

static char crash_host[1536];
static struct timespec crash_started;

static void startup_value(const char *path,const char *key,char *out,size_t capacity) {
    FILE *f=fopen(path,"r");
    if(!f)return;
    char line[1024];
    while(fgets(line,sizeof line,f)) {
        size_t n=strlen(key);
        if(strncmp(line,key,n))continue;
        const char *p=line+n;
        while(*p==' ' || *p=='\t' || *p==':' || *p=='"')++p;
        n=strcspn(p,"\r\n\"");
        if(n>=capacity)n=capacity-1;
        memcpy(out,p,n);out[n]=0;
        break;
    }
    fclose(f);
}

static int executable_id(struct dl_phdr_info *image,size_t unused,void *output) {
    (void)unused;
    if(image->dlpi_name && *image->dlpi_name)return 0;
    for(unsigned i=0;i<image->dlpi_phnum;i++) {
        const ElfW(Phdr) *p=image->dlpi_phdr+i;
        if(p->p_type!=PT_NOTE)continue;
        const unsigned char *data=(const unsigned char *)(image->dlpi_addr+p->p_vaddr);
        size_t left=p->p_filesz;
        while(left>=sizeof(ElfW(Nhdr))) {
            ElfW(Nhdr) note;memcpy(&note,data,sizeof note);
            data+=sizeof note;left-=sizeof note;
            if(note.n_namesz>left || note.n_descsz>left)break;
            size_t name=((size_t)note.n_namesz+3)&~(size_t)3;
            size_t desc=((size_t)note.n_descsz+3)&~(size_t)3;
            if(name>left || desc>left-name)break;
            if(note.n_type==NT_GNU_BUILD_ID && note.n_namesz==4 && !memcmp(data,"GNU",4) && note.n_descsz && note.n_descsz<=64) {
                char *out=(char *)output;
                for(unsigned j=0;j<note.n_descsz;j++)snprintf(out+2*j,3,"%02x",data[name+j]);
                return 1;
            }
            data+=name+desc;left-=name+desc;
        }
    }
    return 1;
}

static void collect_crash_host(void) {
    char distro[120]="unknown",cpu[160]="unknown",ram[40]="unknown",build_id[129]="unknown";
    struct utsname host;
    const int ok=uname(&host)==0;
    startup_value("/etc/os-release","PRETTY_NAME=",distro,sizeof distro);
    startup_value("/proc/cpuinfo","model name",cpu,sizeof cpu);
    startup_value("/proc/meminfo","MemTotal:",ram,sizeof ram);
    dl_iterate_phdr(executable_id,build_id);
    clock_gettime(CLOCK_MONOTONIC,&crash_started);
    snprintf(crash_host,sizeof crash_host,
        "elf_build_id=%s process_bits=%u\nos=%s kernel=%s machine=%s\ncpu=%s online_cpus=%ld ram_total=%s\n",
        build_id,(unsigned)(8*sizeof(void*)),distro,ok?host.release:"unknown",ok?host.machine:"unknown",
        cpu,sysconf(_SC_NPROCESSORS_ONLN),ram);
    for(int card=0;card<16;card++) {
        char path[80],vendor[20]="unknown",device[20]="unknown",driver[80]="unknown";
        snprintf(path,sizeof path,"/sys/class/drm/card%d/device/uevent",card);
        if(access(path,R_OK)!=0)continue;
        startup_value(path,"DRIVER=",driver,sizeof driver);
        snprintf(path,sizeof path,"/sys/class/drm/card%d/device/vendor",card);
        startup_value(path,"",vendor,sizeof vendor);
        snprintf(path,sizeof path,"/sys/class/drm/card%d/device/device",card);
        startup_value(path,"",device,sizeof device);
        size_t used=strlen(crash_host);
        snprintf(crash_host+used,sizeof crash_host-used,"drm_card%d vendor=%s device=%s driver=%s\n",
                 card,vendor,device,driver);
    }
}

/* Work with the interrupted PC, even if it points into a driver loaded well
 * after startup. Preserve the mmap file offset for PIE and shared objects. */
static uintptr_t map_hex(const char **cursor) {
    uintptr_t v=0;
    for(;;++*cursor) {
        char c=**cursor;
        if(c>='0' && c<='9')v=(v<<4)+(unsigned)(c-'0');
        else if(c>='a' && c<='f')v=(v<<4)+(unsigned)(c-'a'+10);
        else return v;
    }
}
static int crash_ip_map(uintptr_t pc,char *out,size_t capacity,uintptr_t *offset) {
    int fd=open("/proc/self/maps",O_RDONLY|O_CLOEXEC);
    if(fd<0)return 0;
    char block[2048],line[512];size_t used=0;
    for(unsigned batch=0;batch<512;batch++) {
        ssize_t n=read(fd,block,sizeof block);
        if(n<=0)break;
        for(ssize_t i=0;i<n;i++) {
            if(block[i]!='\n') {
                if(used+1<sizeof line)line[used++]=block[i];
                continue;
            }
            line[used]=0;
            const char *p=line;
            uintptr_t start=map_hex(&p);
            uintptr_t end=0;
            if(*p=='-'){++p;end=map_hex(&p);}
            if(pc>=start && pc<end) {
                while(*p==' ')++p;
                while(*p && *p!=' ')++p; /* permissions */
                while(*p==' ')++p;
                *offset=pc-start+map_hex(&p);
                size_t j=0;
                for(;j<used && j+1<capacity;j++)out[j]=line[j];
                out[j]=0;
                close(fd);return 1;
            }
            used=0;
        }
    }
    close(fd);return 0;
}
typedef struct {char data[2048];size_t used;} crash_incident;
static void incident_text(crash_incident *log,const char *s) {
    while(*s && log->used+1<sizeof log->data)log->data[log->used++]=*s++;
    log->data[log->used]=0;
}
static void incident_number(crash_incident *log,uint64_t value,unsigned base) {
    char digits[24];size_t n=sizeof digits-1;digits[n]=0;
    do {digits[--n]="0123456789abcdef"[value%base];value/=base;}while(value);
    incident_text(log,digits+n);
}
static void incident_proc(crash_incident *log,const char *path,const char *key) {
    int fd=open(path,O_RDONLY|O_CLOEXEC);
    if(fd<0)return;
    char data[3072];
    ssize_t n=read(fd,data,sizeof data-1);
    close(fd);
    if(n<=0)return;
    data[n]=0;
    const char *p=data;
    while(*p) {
        const char *start=p,*k=key;
        while(*k && *p==*k){++p;++k;}
        while(*p && *p!='\n')++p;
        if(!*k) {
            data[p-data]=0;incident_text(log,start);incident_text(log,"\n");return;
        }
        if(*p)++p;
    }
}
static void describe_incident(crash_incident *log,const siginfo_t *info,const void *context) {
    struct timespec now;
    incident_text(log,"pid=");incident_number(log,(unsigned)getpid(),10);
    incident_text(log," tid=");incident_number(log,(unsigned)syscall(SYS_gettid),10);
    if(clock_gettime(CLOCK_REALTIME,&now)==0) {
        incident_text(log," unix_time=");incident_number(log,(uint64_t)now.tv_sec,10);
    }
    if(clock_gettime(CLOCK_MONOTONIC,&now)==0) {
        int64_t ms=(int64_t)(now.tv_sec-crash_started.tv_sec)*1000+(now.tv_nsec-crash_started.tv_nsec)/1000000;
        incident_text(log," elapsed_ms=");incident_number(log,ms>0?(uint64_t)ms:0,10);
    }
    if(info) {
        incident_text(log," si_code=");
        if(info->si_code<0)incident_text(log,"-");
        incident_number(log,info->si_code<0?0u-(unsigned)info->si_code:(unsigned)info->si_code,10);
        if(info->si_code>0 && info->si_signo!=SIGABRT) {
            incident_text(log," fault_address=0x");incident_number(log,(uintptr_t)info->si_addr,16);
        } else if(info->si_code==SI_USER || info->si_code==SI_TKILL || info->si_code==SI_QUEUE) {
            incident_text(log," sender_pid=");incident_number(log,(unsigned)info->si_pid,10);
        }
    }
    incident_text(log,"\n");
    if(context) {
        const ucontext_t *u=(const ucontext_t *)context;
#if defined(__x86_64__)
        uintptr_t pc=u->uc_mcontext.gregs[REG_RIP],sp=u->uc_mcontext.gregs[REG_RSP];
#elif defined(__i386__)
        uintptr_t pc=u->uc_mcontext.gregs[REG_EIP],sp=u->uc_mcontext.gregs[REG_ESP];
#else
        uintptr_t pc=0,sp=0;(void)u;
#endif
        char mapping[512]="unavailable";
        uintptr_t offset=0;
        int mapped=crash_ip_map(pc,mapping,sizeof mapping,&offset);
        incident_text(log,"host_ip=0x");incident_number(log,pc,16);
        incident_text(log," host_sp=0x");incident_number(log,sp,16);
        if(mapped){incident_text(log," ip_file_offset=0x");incident_number(log,offset,16);}
        incident_text(log,"\nip_mapping=");incident_text(log,mapping);incident_text(log,"\n");
#if defined(__x86_64__)
        static const int registers[]={REG_RAX,REG_RBX,REG_RCX,REG_RDX,REG_RSI,REG_RDI,REG_RBP,REG_R8,REG_R9,REG_R10,REG_R11,REG_R12,REG_R13,REG_R14,REG_R15,REG_EFL};
        static const char *const labels[]={"rax","rbx","rcx","rdx","rsi","rdi","rbp","r8","r9","r10","r11","r12","r13","r14","r15","flags"};
#elif defined(__i386__)
        static const int registers[]={REG_EAX,REG_EBX,REG_ECX,REG_EDX,REG_ESI,REG_EDI,REG_EBP,REG_EFL};
        static const char *const labels[]={"eax","ebx","ecx","edx","esi","edi","ebp","flags"};
#endif
#if defined(__x86_64__) || defined(__i386__)
        incident_text(log,"host_registers");
        for(unsigned i=0;i<sizeof registers/sizeof *registers;i++) {
            incident_text(log," ");incident_text(log,labels[i]);incident_text(log,"=0x");
            incident_number(log,(uintptr_t)u->uc_mcontext.gregs[registers[i]],16);
        }
        incident_text(log,"\n");
#endif
    }
    incident_proc(log,"/proc/self/status","VmRSS:");
    incident_proc(log,"/proc/self/status","Threads:");
    incident_proc(log,"/proc/meminfo","MemAvailable:");
}
#endif
