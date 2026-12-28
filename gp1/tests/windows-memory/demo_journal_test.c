/* Actual mission journal/clip lifecycle; no game, assets, audio or input. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "host.h"
#include "win32hle.h"
#include "demo_tools.h"
#include "demo_bar.h"
#include "camera_tools.h"
#include "windows_demo_storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
/* Freeze only filename time, so repeated clips cannot cross a wall-clock second. */
time_t gp_demo_tools_test_time(void){return (time_t)1763136000;}
void gp_input_snapshot(uint8_t k[256],unsigned *b,int *f,unsigned *g){memset(k,0,256);*b=0;*f=1;*g=1;}
void gp_controls_strafe_menu(void){}
int gp_controls_strafe_record_direction(void){return 0;}
unsigned gp_controls_strafe_record_timer(void){return 0;}
void gp_controls_strafe_replay_timer(unsigned t){(void)t;}
void gp_controls_strafe_replay_direction(int d){(void)d;}
int gp_camera_tools_timestopped(void){return 0;}
void gp_camera_tools_playback_paused(int p){(void)p;}
void gp_camera_tools_playback(int p){(void)p;}
/* Offline film capture is unavailable on Windows. The ordinary journal
 * lifecycle must never change the camera's film lens. */
void gp_camera_tools_film_lens(unsigned mm){
    fprintf(stderr,"Unexpected camera film lens request: %u\n",mm);
    exit(1);
}
void gp_demo_bar_reset(void){}
int gp_demo_bar_input(const uint8_t k[256],const struct gp_input_sample *s,int f,unsigned g){(void)k;(void)s;(void)f;(void)g;return 0;}
int gp_camera_tools_input(uint32_t *m,const uint8_t k[256],const struct gp_input_sample *s,int f,unsigned g){(void)m;(void)k;(void)s;(void)f;(void)g;return 0;}
uint8_t gp_native_shadow_animation_visibility(uint32_t flags,uint8_t current){(void)flags;return current;}
static void require(int ok,const char *what){if(!ok){fprintf(stderr,"FAIL %s: %s\n",what,gp_demo_tools_status());exit(1);}}
static unsigned journals,clips,parts;
static int visit(const char *name,void *unused){(void)unused;size_t n=strlen(name);if(!strncmp(name,".session-",9))journals++;if(n>=4&&!strcmp(name+n-4,".gpd"))clips++;if(n>=5&&!strcmp(name+n-5,".part"))parts++;return 1;}
static void counts(const char *dir,unsigned j,unsigned c){journals=clips=parts=0;require(!gp_demo_storage_enumerate(dir,visit,NULL),"enumerate");require(journals==j&&clips==c,"journal/clip counts");}
static void candidate(char *out,size_t size,const char *first,unsigned serial){size_t n=strlen(first);require(n>8,"generated clip suffix");require(snprintf(out,size,"%.*s%04u.gpd",(int)(n-8),first,serial)<(int)size,"candidate path");}
static void put(const char *file,const void *bytes,size_t size){FILE *f=gp_demo_storage_open_exclusive(file,"w+b",0);require(f!=NULL,"new private collision fixture");require(fwrite(bytes,1,size,f)==size&&!fflush(f)&&!gp_demo_storage_flush(f),"flush collision fixture");require(!fclose(f),"close collision fixture");}
static void unchanged(const char *file,const void *expected,size_t size){unsigned char bytes[256+5*288];require(size<=sizeof bytes,"comparison size");FILE *f=gp_demo_storage_fopen(file,"rb");require(f!=NULL,"open preserved fixture");require(fread(bytes,1,size,f)==size&&fgetc(f)==EOF&&!memcmp(bytes,expected,size),"preexisting bytes unchanged");fclose(f);}
static void clip(const char *file,unsigned records,unsigned first,unsigned end){unsigned char bytes[256+5*288];FILE *f=gp_demo_storage_fopen(file,"rb");require(f!=NULL,"read new clip");size_t size=256+records*288;require(size<=sizeof bytes&&fread(bytes,1,size,f)==size&&fgetc(f)==EOF,"new clip exact length");fclose(f);require(!memcmp(bytes,"GPNDEMO2",8)&&bytes[32]==records&&bytes[40]==first&&bytes[56]==end,"new clip history and endpoint");}
static void step(unsigned time){MEM32(0x509e90)=time;gp_demo_tools_capture();gp_demo_tools_record_write(time,0x10);}
int main(void){
    wchar_t temp[4096],root[4096],demos[4096];char utf8[16384],dir[16384];
    DWORD n=GetTempPathW(4096,temp);require(n&&n<4096,"private temp path");
    require(swprintf(root,4096,L"\\\\?\\%lsjournal-\x03a9-%lu",temp,GetCurrentProcessId())>0,"extended Unicode path");
    require(CreateDirectoryW(root,NULL)!=0,"new private root");
    require(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,root,-1,utf8,sizeof utf8,NULL,NULL)>0,"UTF8 root");
    require(snprintf(dir,sizeof dir,"%s\\demos",utf8)<(int)sizeof dir,"demos path");
    recomp_host_init();require(hle_vm_reserve(0x400000,0x140000)==0x400000,"guest fixture memory");mach_enter();
    MEM32(0x531314)=0x510000;MEM8(0x509e88)=2;MEM8(0x504fdd)=1;
    MEM32(0x531938)=1280;MEM32(0x53193c)=720;
    gp_demo_tools_init(utf8);require(gp_demo_tools_directory_ready(),"demos init");
    gp_demo_tools_history_enabled(0);gp_demo_tools_restart();step(16);counts(dir,0,0);
    require(!gp_demo_tools_record_start(),"ordinary campaign mode creates no disk journal");
    require(!MEM32(0x509e60)&&!MEM32(0x509e64)&&MEM8(0x509e88)==2,"disabled history leaves campaign flags unchanged");
    gp_demo_tools_history_enabled(1);
    gp_demo_tools_restart();step(16);require(gp_demo_tools_record_start(),"mission history permits clip start");
    counts(dir,1,0);step(32);gp_demo_tools_stop();counts(dir,1,1);
    require(gp_demo_tools_count()==1,"published clip listed");
    char file[16384];require(snprintf(file,sizeof file,"%s\\%s",dir,gp_demo_tools_name(0))<(int)sizeof file,"clip path");
    FILE *f=gp_demo_storage_fopen(file,"rb");require(f!=NULL,"read actual clip");
    unsigned char bytes[256+2*288];require(fread(bytes,1,sizeof bytes,f)==sizeof bytes&&fgetc(f)==EOF,"header plus two records");fclose(f);
    require(!memcmp(bytes,"GPNDEMO2",8)&&bytes[12]==2&&bytes[32]==2&&bytes[40]==1&&bytes[48]==16&&bytes[56]==32,"clip contains preceding history and clip event");
    char first[16384];strcpy(first,file);
    require(gp_demo_tools_record_start(),"second clip starts within identical filename second");step(48);gp_demo_tools_stop();counts(dir,1,2);
    require(!parts,"successful clips leave no partial file");unchanged(first,bytes,sizeof bytes);
    char second[16384];candidate(second,sizeof second,first,1);clip(second,3,2,48);
    /* A partial belongs to another interrupted/active recording: never touch it.
     * A final file appears after capture starts, exercising a publication race. */
    char sentinel[16384],other[16384],third[16384];
    require(snprintf(sentinel,sizeof sentinel,"%s.part",first)<(int)sizeof sentinel,"sentinel path");put(sentinel,"owned by another writer",23);
    require(gp_demo_tools_record_start(),"skip occupied partial candidate");
    candidate(other,sizeof other,first,2);put(other,bytes,sizeof bytes);
    step(64);gp_demo_tools_stop();counts(dir,1,4);require(parts==1,"only preexisting partial remains");
    candidate(third,sizeof third,first,3);clip(third,4,3,64);
    unchanged(first,bytes,sizeof bytes);unchanged(other,bytes,sizeof bytes);unchanged(sentinel,"owned by another writer",23);
    require(gp_demo_tools_record_start(),"empty clip can start after collisions");gp_demo_tools_stop();counts(dir,1,4);require(parts==1,"empty clip removes only its own partial");
    require(!gp_demo_storage_unlink(sentinel),"remove private partial sentinel");
    /* Hold the owned .part without delete sharing: publication must fail rather
     * than hide a genuine access error by trying unrelated target names. */
    require(gp_demo_tools_record_start(),"start real publication failure fixture");step(80);
    wchar_t held[16384];require(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,sentinel,-1,held,16384)>0,"held path conversion");
    HANDLE lock=CreateFileW(held,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,0,NULL);require(lock!=INVALID_HANDLE_VALUE,"deny delete sharing on actual partial");
    gp_demo_tools_stop();counts(dir,1,4);require(parts==1&&strstr(gp_demo_tools_status(),"Recording kept as .part")!=NULL,"real publication failure retains partial");
    require(CloseHandle(lock)!=0,"release private publication lock");clip(sentinel,5,4,80);require(!gp_demo_storage_unlink(sentinel),"remove retained private failure fixture");
    unchanged(first,bytes,sizeof bytes);unchanged(other,bytes,sizeof bytes);
    gp_demo_tools_mission_end();counts(dir,0,4);require(!parts,"no owned partial leaks");
    require(!MEM32(0x509e60)&&!MEM32(0x509e64)&&MEM8(0x509e88)==2,"campaign state unaffected");
    require(!gp_demo_tools_record_start(),"closed mission cannot reuse journal");
    gp_demo_tools_restart();step(16);counts(dir,1,4);
    gp_demo_tools_shutdown();counts(dir,0,4);
    /* Frontend and an ordinary mission restart also release the private handle. */
    gp_demo_tools_init(utf8);gp_demo_tools_restart();gp_demo_tools_restart();counts(dir,1,4);
    gp_demo_tools_frontend();counts(dir,0,4);gp_demo_tools_shutdown();
    gp_demo_tools_refresh();
    for(unsigned i=0;i<gp_demo_tools_count();i++){snprintf(file,sizeof file,"%s\\%s",dir,gp_demo_tools_name(i));require(!gp_demo_storage_unlink(file),"remove private clip");}
    swprintf(demos,4096,L"%ls\\demos",root);require(RemoveDirectoryW(demos)!=0,"no leftover journal or partial");
    gp_demo_tools_restart();require(strstr(gp_demo_tools_status(),"Cannot create mission input history (errno=")!=NULL,"real open failure has errno diagnostic");
    require(!gp_demo_tools_record_start(),"open failure leaves recording disabled");gp_demo_tools_shutdown();
    require(RemoveDirectoryW(root)!=0,"remove private fixture");
    mach_leave();puts("Windows mission journal lifecycle passed");return 0;
}

/* Attract-demo observation is outside this journal transport fixture.
 * Production links the real observer; these off-mode seams have no writes. */
void gp_attract_log_frame(void) {}
void gp_attract_log_buffer(uint32_t buffer) { (void)buffer; }
void gp_attract_log_record(void) {}
void gp_attract_log_step(void) {}
