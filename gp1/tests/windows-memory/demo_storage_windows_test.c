#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <strsafe.h>
#include "windows_demo_storage.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char root[1024],directory[1100];
static void require(int ok,const char *what){if(!ok){fprintf(stderr,"FAIL: %s (winerr=%lu errno=%d)\n",what,GetLastError(),errno);exit(1);}}
static void put_file(const char *path,const char *text){FILE *f=gp_demo_storage_open_exclusive(path,"w+b",0);require(f!=NULL,"exclusive file create");require(fwrite(text,1,strlen(text),f)==strlen(text),"write fixture");require(fflush(f)==0&&gp_demo_storage_flush(f)==0,"flush fixture");require(fclose(f)==0,"close fixture");}
static unsigned visited;
static int visit(const char *name,void *ctx){(void)ctx;if(strstr(name,".gpd"))visited++;return 1;}
typedef struct {const char *source,*target;LONG *wins;} Race;
static DWORD WINAPI publish_thread(void *arg){Race *r=arg;if(!gp_demo_storage_publish(r->source,r->target))InterlockedIncrement(r->wins);return 0;}
static void utf8(const wchar_t *wide,char *out,int capacity){int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide,-1,out,capacity,NULL,NULL);require(n>0,"path utf8 conversion");}
static int read_file(const char *path,char *out,size_t capacity){FILE *f=gp_demo_storage_fopen(path,"rb");if(!f)return 0;size_t n=fread(out,1,capacity-1,f);out[n]=0;fclose(f);return (int)n;}
static unsigned journal_names;
static int count_journal(const char *name,void *unused){(void)unused;if(!strncmp(name,".session-",9))journal_names++;return 1;}
static void test_journals(const wchar_t *base){
    wchar_t parents[5][4096];char dir[16384],sentinel[16464],content[128];
    swprintf(parents[0],4096,L"\\\\?\\%ls\\journal-\x03a9",base);
    require(CreateDirectoryW(parents[0],NULL)!=0,"private Unicode journal directory");
    for(unsigned i=1;i<5;i++){
        swprintf(parents[i],4096,L"%ls\\long-private-journal-directory-abcdefghijklmnopqrstuvwxyz-0123456789",parents[i-1]);
        require(CreateDirectoryW(parents[i],NULL)!=0,"create long-path journal parent");
    }
    require(wcslen(parents[4])>MAX_PATH,"exercise extended path beyond MAX_PATH");
    utf8(parents[4],dir,sizeof dir);
    snprintf(sentinel,sizeof sentinel,"%s\\.session-%lu-1.tmp",dir,GetCurrentProcessId());
    put_file(sentinel,"preserve collision");
    FILE *a=gp_demo_storage_open_journal(dir),*b=gp_demo_storage_open_journal(dir);
    require(a&&b,"two simultaneous unique long-path journals, first candidate collision");
    require(fwrite("history-A",1,9,a)==9&&fflush(a)==0,"write first journal");
    require(fwrite("history-B",1,9,b)==9&&fflush(b)==0,"write second journal");
    require(!fseeko(a,0,SEEK_SET)&&fread(content,1,9,a)==9&&!memcmp(content,"history-A",9),"seek/read first journal");
    require(!fseeko(b,0,SEEK_SET)&&fread(content,1,9,b)==9&&!memcmp(content,"history-B",9),"independent second journal");
    require(!fclose(a)&&!fclose(b),"close temporary journal handles");
    journal_names=0;require(!gp_demo_storage_enumerate(dir,count_journal,NULL)&&journal_names==1,"only preexisting collision remains after close");
    require(read_file(sentinel,content,sizeof content)>0&&!strcmp(content,"preserve collision"),"collision bytes preserved");
    require(!gp_demo_storage_unlink(sentinel),"remove private sentinel");
    require(RemoveDirectoryW(parents[4])!=0,"no leaked temporary journal");
    errno=0;require(!gp_demo_storage_open_journal(dir)&&errno==ENOENT,"missing directory reports failure without fallback");
    for(int i=3;i>=0;i--)require(RemoveDirectoryW(parents[i])!=0,"remove long-path private parents");
    errno=0;require(!gp_demo_storage_open_journal(NULL)&&errno==EINVAL,"NULL directory rejected");
    errno=0;require(!gp_demo_storage_open_journal("")&&errno==EINVAL,"empty directory rejected");
    puts("Windows journal storage: Unicode/extended long paths, collisions, independent streams and cleanup passed");
}
int main(void){
    wchar_t temp[MAX_PATH],wide_root[MAX_PATH];DWORD n=GetTempPathW(MAX_PATH,temp);require(n&&n<MAX_PATH,"temp path");
    require(SUCCEEDED(StringCchPrintfW(wide_root,MAX_PATH,L"%sgpdemo-Ω-%lu",temp,GetCurrentProcessId())),"fixture path format");
    utf8(wide_root,root,sizeof root);snprintf(directory,sizeof directory,"%s/demos",root);
    require(gp_demo_storage_mkdir(root)==0,"create private root");require(gp_demo_storage_mkdir(directory)==0,"create demos directory");
    test_journals(wide_root);
    require(gp_demo_storage_mkdir(directory)==0,"existing directory succeeds");
    char conflict[1200];snprintf(conflict,sizeof conflict,"%s/not-directory",root);put_file(conflict,"file");
    require(gp_demo_storage_mkdir(conflict)!=0,"existing file conflicts with directory");
    char missing[1200];snprintf(missing,sizeof missing,"%s/missing/child",root);require(gp_demo_storage_mkdir(missing)!=0,"missing parent rejected");
    struct tm converted;time_t known=(time_t)1762752000;require(gp_demo_storage_localtime(known,&converted)==0,"local timestamp conversion");
    char stamp[40];require(strftime(stamp,sizeof stamp,"%Y%m%d-%H%M%S",&converted)>0,"timestamp format");require(strlen(stamp)==15&&stamp[8]=='-',"stable timestamp shape");
    char first[1200],second[1200],target[1200],partial[1200];snprintf(first,sizeof first,"%s/first.part",directory);snprintf(second,sizeof second,"%s/second.part",directory);snprintf(target,sizeof target,"%s/mission-01-%s-0000.gpd",directory,stamp);snprintf(partial,sizeof partial,"%s/interrupted.part",directory);
    put_file(first,"complete-A");require(gp_demo_storage_publish(first,target)==0,"atomic publication succeeds");
    char content[128];require(read_file(target,content,sizeof content)>0&&!strcmp(content,"complete-A"),"published file is readable and complete");
    put_file(second,"complete-B");require(gp_demo_storage_publish(second,target)!=0,"existing target is not replaced");
    require(read_file(target,content,sizeof content)>0&&!strcmp(content,"complete-A"),"collision preserves target bytes");
    FILE *interrupted=gp_demo_storage_open_exclusive(partial,"w+b",0);require(interrupted!=NULL,"interrupted file create");fwrite("partial",1,7,interrupted);fclose(interrupted);
    require(read_file(target,content,sizeof content)>0&&!strcmp(content,"complete-A"),"partial data never appears at completed target");
    FILE *readonly=gp_demo_storage_fopen(target,"rb");require(readonly!=NULL,"read-only flush fixture");require(gp_demo_storage_flush(readonly)!=0,"flush failure is reported");fclose(readonly);
    require(gp_demo_storage_enumerate(directory,visit,NULL)==0&&visited>=1,"Unicode directory enumeration");
    char race_a[1200],race_b[1200],race_target[1200];snprintf(race_a,sizeof race_a,"%s/race-a.part",directory);snprintf(race_b,sizeof race_b,"%s/race-b.part",directory);snprintf(race_target,sizeof race_target,"%s/race.gpd",directory);
    put_file(race_a,"winner-A");put_file(race_b,"winner-B");LONG wins=0;Race a={race_a,race_target,&wins},b={race_b,race_target,&wins};
    HANDLE ta=CreateThread(NULL,0,publish_thread,&a,0,NULL),tb=CreateThread(NULL,0,publish_thread,&b,0,NULL);require(ta&&tb,"concurrent publishers start");
    WaitForSingleObject(ta,INFINITE);WaitForSingleObject(tb,INFINITE);CloseHandle(ta);CloseHandle(tb);
    require(wins==1,"exactly one concurrent no-replace publisher wins");require(read_file(race_target,content,sizeof content)>0&&(!strcmp(content,"winner-A")||!strcmp(content,"winner-B")),"concurrent publication is one complete winner");
    visited=0;require(gp_demo_storage_enumerate(directory,visit,NULL)==0&&visited>=2,"completed recordings enumerated");
    gp_demo_storage_unlink(target);gp_demo_storage_unlink(race_target);gp_demo_storage_unlink(second);gp_demo_storage_unlink(partial);gp_demo_storage_unlink(conflict);
    gp_demo_storage_unlink(race_a);gp_demo_storage_unlink(race_b);
    wchar_t dirwide[MAX_PATH];int wn=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,root,-1,dirwide,MAX_PATH);require(wn>0,"cleanup path conversion");
    wchar_t child[MAX_PATH];swprintf(child,MAX_PATH,L"%s\\demos",dirwide);require(RemoveDirectoryW(child)!=0,"remove private demos fixture");require(RemoveDirectoryW(dirwide)!=0,"remove private root fixture");
    puts("Windows demo storage tests passed");return 0;
}
