/* Native input journals. Original action dispatch, events and mission restart
 * reconstruct state; native files never serialize process pointers/host handles. */
#include "demo_film.h"
#include "attract_log.h"
#include "win32hle.h"
#include "demo_tools.h"
#include "demo_bar.h"
#include "demo_shape_ids.inc"
#include "input_host.h"
#include "controls_strafe.h"
#include "camera_tools.h"
#include "render/shadows/native_shadow_live.h"
#ifdef _WIN32
#include "windows_demo_storage.h"
#include <errno.h>
#else
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#endif
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#ifndef _WIN32
#include <unistd.h>
#endif

enum { HEADER=256, RECORD=288, MAX_FILES=256 };
static const unsigned saved_addresses[]={0x531a0c,0x531a10,0x5319f8,0x5324b8,0x509e5c,0x5324bc,0x531a14,0x5052b0};
static const unsigned rules[]={0x531a10,0x5319f8,0x531a14,0x5052b0};
static const unsigned view_words[]={0x53116c,0x53117c,0x531150,0x509444,0x509458,0x531240,0x531224,0x531228,0x50944c};
static uint32_t saved_values[8],saved_ammo[17];
static uint8_t saved_mission,saved_continuation,saved_difficulty;
static int isolation,mode,have_input,initial,live_poll,restarting,restart_paused,virtual_clock,seeking,at_end,play_failed;
static unsigned version=2,listed,last_host,raw_clock,journal_raw,divergences;
static uint64_t count,cursor,elapsed,clip_first,clip_time,end_time,target_time,journal_count,journal_time,output_count;
static uint64_t output_complete_count,output_complete_time;
static char directory[4096],partial[4096],completed[4096],message[192]="R records from the current moment";
static char names[MAX_FILES][96];static unsigned missions[MAX_FILES];
static FILE *journal,*writer,*reader;
static int history_enabled=1;
static uint8_t header[HEADER],journal_header[HEADER],input[RECORD],next_record[RECORD],scan_input[RECORD];
static int next_ready,scan_pending;
static uint8_t replay_frame_phase;
static uint8_t world_effect[RECORD];
static int effect_pending;
enum { EFFECT = 4, LINKED_EFFECT = 5, EFFECT_POINTS = 40, EFFECT_DESCRIPTOR = 64, EFFECT_AXIS = 68,
       EFFECT_ANGLE = 72, EFFECT_CLOCK = 76, LINK_SEGMENT = 80, LINK_SHAPE = 108, LINK_ROTATION = 112, FRAME_PHASE = 264 };
/* Layout 7: was the step simulated paused, and the slide's timer before it. */
enum { LAYOUT = 7, STEP_PAUSED = 265, SLIDE_TIMER = 266 };
static int input_paused,input_due;static uint32_t step_time,step_mask;
static uint32_t scan_time;
enum { VIS_CHUNK_BYTES=RECORD-40, MAX_VIS_QUERIES=65536 };
static uint8_t input_vis[MAX_VIS_QUERIES],scan_vis[MAX_VIS_QUERIES],play_vis[MAX_VIS_QUERIES];
static uint8_t animation_input[RECORD],animation_vis[MAX_VIS_QUERIES];
static int animation_pending;
static uint32_t animation_time,animation_vis_count;
static uint32_t input_vis_count,scan_vis_count,play_vis_count,play_vis_next,play_vis_cursor;
static int play_vis_ready=1,vis_scope,vis_bad;
static uint32_t guest_buffer;
static unsigned header_size=HEADER,record_size=RECORD;
static uint8_t hot_previous[256];static unsigned hot_generation;static int hot_focus,hot_seen;
static uint32_t read32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void write32(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));}
static uint64_t read64(const uint8_t *p){return read32(p)|(uint64_t)read32(p+4)<<32;}
static void write64(uint8_t *p,uint64_t v){write32(p,(uint32_t)v);write32(p+4,(uint32_t)(v>>32));}
static void status(const char *s){
    if(gp_film_target() && strncmp(s,"Loading recording",17) && strcmp(s,"Playback ready") && strcmp(s,"End of recording"))
        gp_film_fail(s);
    snprintf(message,sizeof message,"%s",s);fprintf(stderr,"[demo] %s\n",message);}
/* A status the player also sees in flight. Only starting and stopping a recording use it. */
static int sign_on;static uint32_t sign_time;
static void sign(const char *s){status(s);sign_on=1;sign_time=hle_ticks_ms();}
static int path(char *out,size_t size,const char *name){
#ifdef _WIN32
    /* Windows startup resolves private roots to extended-length paths. Their
     * namespace requires backslashes; a forward slash can make enumeration
     * and recording paths invalid even though ordinary Win32 paths accept it. */
    return snprintf(out,size,"%s\\%s",directory,name)<(int)size;
#else
    return snprintf(out,size,"%s/%s",directory,name)<(int)size;
#endif
}
#ifdef _WIN32
static FILE *open_path(const char *name,const char *mode){return gp_demo_storage_fopen(name,mode);}
static int remove_path(const char *name){return gp_demo_storage_unlink(name);}
#else
static FILE *open_path(const char *name,const char *mode){return fopen(name,mode);}
static int remove_path(const char *name){return unlink(name);}
#endif
static int file_header(FILE *f,uint8_t h[HEADER],unsigned *v,uint64_t *n){
    memset(h,0,HEADER);if(fread(h,1,128,f)!=128)return 0;
    *v=read32(h+8);unsigned hs,rs;
    if(*v==1&&!memcmp(h,"GPNDEMO1",8)){hs=128;rs=32;*n=read32(h+28);}
    else if(*v==2&&!memcmp(h,"GPNDEMO2",8)){
        if(fread(h+128,1,128,f)!=128)return 0;
        hs=HEADER;rs=RECORD;*n=read64(h+32);
        if(read32(h+28)<5 || read32(h+28)>LAYOUT)return 0;
        if(read64(h+40)>=*n||read64(h+48)>read64(h+56))return 0;
    }else return 0;
    if(!*n||read32(h+12)>=47||read32(h+12)==35||read32(h+16)>4)return 0;
    if(fseeko(f,0,SEEK_END))return 0;
    off_t size=ftello(f);if(size<(off_t)hs||((uint64_t)size-hs)%rs||((uint64_t)size-hs)/rs!=*n)return 0;
    return fseeko(f,hs,SEEK_SET)==0;
}
static int consider_entry(const char *entry,void *unused){
    (void)unused;if(listed>=MAX_FILES)return 0;
    size_t n=strlen(entry);if(n<5||n>=sizeof names[0]||strcmp(entry+n-4,".gpd"))return 1;
    char p[4096];uint8_t h[HEADER];unsigned v;uint64_t count_in;if(!path(p,sizeof p,entry))return 1;
    FILE *f=open_path(p,"rb");if(!f)return 1;int good=file_header(f,h,&v,&count_in);fclose(f);if(!good)return 1;
    memcpy(names[listed],entry,n+1);missions[listed++]=read32(h+12)+1;return listed<MAX_FILES;
}
void gp_demo_tools_refresh(void){
    listed=0;if(!directory[0])return;
#ifdef _WIN32
    gp_demo_storage_enumerate(directory,(GPDemoDirectoryVisit)consider_entry,NULL);
#else
    DIR *d=opendir(directory);if(!d)return;struct dirent *entry;
    while((entry=readdir(d))&&listed<MAX_FILES)consider_entry(entry->d_name,NULL);
    closedir(d);
#endif
    for(unsigned i=0;i<listed;i++)for(unsigned j=i+1;j<listed;j++)if(strcmp(names[i],names[j])<0){
        char temp[96];memcpy(temp,names[i],96);memcpy(names[i],names[j],96);memcpy(names[j],temp,96);
        unsigned m=missions[i];missions[i]=missions[j];missions[j]=m;
    }
}
void gp_demo_tools_init(const char *save){
#ifdef _WIN32
    const char *separator="\\";
#else
    const char *separator="/";
#endif
    if(!save||snprintf(directory,sizeof directory,"%s%s%s",save,separator,"demos")>=(int)sizeof directory){directory[0]=0;status("Demo directory path is too long");return;}
#ifdef _WIN32
    if(gp_demo_storage_mkdir(directory)){directory[0]=0;status("Cannot create demos directory");return;}
#else
    if(mkdir(directory,0700)&&errno!=EEXIST){directory[0]=0;status("Cannot create demos directory");return;}
#endif
    gp_demo_tools_refresh();
}
int gp_demo_tools_directory_ready(void){return directory[0]!=0;}
unsigned gp_demo_tools_count(void){return listed;}
const char *gp_demo_tools_name(unsigned i){return i<listed?names[i]:"";}
unsigned gp_demo_tools_mission(unsigned i){return i<listed?missions[i]:0;}
const char *gp_demo_tools_status(void){return message;}
const char *gp_demo_tools_sign(uint32_t now){
    if(sign_on&&(mode==2||now-sign_time>=GP_DEMO_SIGN_MS))sign_on=0;
    return sign_on?message:NULL;
}
int gp_demo_tools_mode(void){return mode;}
unsigned gp_demo_tools_version(void){return version;}
uint64_t gp_demo_tools_duration_ms64(void){return end_time>=clip_time?end_time-clip_time:0;}
uint64_t gp_demo_tools_position_ms64(void){return elapsed>clip_time?elapsed-clip_time:0;}
int gp_demo_tools_paused(void){return gp_camera_tools_timestopped();}
void gp_demo_tools_set_paused(int paused){gp_camera_tools_playback_paused(paused||play_failed);last_host=hle_ticks_ms();}
static int mission(void){return MEM32(0x531314)&&MEM8(0x509e88)<47&&MEM8(0x509e88)!=35;}
static void snapshot(void){
    if(isolation)return;
    for(unsigned i=0;i<8;i++)saved_values[i]=MEM32(saved_addresses[i]);
    memcpy(saved_ammo,hle_ptr(0x531274),sizeof saved_ammo);
    saved_mission=MEM8(0x509e88);saved_continuation=MEM8(0x50506f);saved_difficulty=MEM8(0x504fdd);isolation=1;
}
static void free_playback(void){if(reader)fclose(reader);reader=NULL;next_ready=0;cursor=0;virtual_clock=0;}
static void close_journal(void){if(journal)fclose(journal);journal=NULL;journal_count=journal_time=0;step_time=step_mask=0;have_input=initial=scan_pending=animation_pending=effect_pending=vis_scope=vis_bad=0;}
void gp_demo_tools_history_enabled(int enabled){history_enabled=!!enabled;if(!history_enabled){gp_demo_tools_record_close();close_journal();}}
static uint32_t mission_record_for_node(uint32_t node){
    uint32_t object=node?MEM32(node+0xc):0;return object?MEM32(object+0x68):0;
}
static uint32_t node_id(uint32_t node){
    if(!node)return UINT32_MAX;
    uint32_t record=mission_record_for_node(node);if(record)return MEM32(record+4);
    /* Non-mission traffic has no mission ID. Its bounded list ordinal is
     * deterministic under replay; the high bit distinguishes that fallback. */
    uint32_t current=MEM32(0x51dc14);
    for(unsigned index=0;current&&index<65536;current=MEM32(current),index++)if(current==node)return 0x80000000u|index;
    return UINT32_MAX;
}
static uint32_t find_scan_node(uint32_t id){
    if(id==UINT32_MAX)return 0;
    int ordinal=!!(id&0x80000000u);if(ordinal&&(id&0x7fff0000u))return 0;
    uint32_t node=MEM32(0x51dc14);
    /* Runtime-owned list only: file data supplies IDs, never guest pointers. */
    for(unsigned index=0;node&&index<65536;node=MEM32(node),index++){
        uint32_t record=mission_record_for_node(node);
        if(ordinal){if(index==(id&0xffffu))return record?0:node;}
        else if(record&&MEM32(record+4)==id)return node;
    }
    return 0;
}
static uint32_t state_hash(void){
    uint32_t hash=2166136261u,values[7]={MEM32(0x50b030),MEM32(0x50b034),MEM16(0x5095b4),MEM16(0x5095b6),0,0,0};
    uint32_t player=MEM32(0x531180),tr=player?MEM32(player+0x2c):0;
    if(tr)memcpy(values+4,hle_ptr(tr+0x68),12);
    for(unsigned i=0;i<7;i++){hash^=values[i];hash*=16777619u;}return hash;
}
static void start_journal(void){
    close_journal();if(!history_enabled||!directory[0]||MEM32(0x509e64))return;
#ifdef _WIN32
    journal=gp_demo_storage_open_journal(directory);
    if(!journal){int error=errno;char diagnostic[192];
        snprintf(diagnostic,sizeof diagnostic,"Cannot create mission input history (errno=%d: %s)",error,strerror(error));
        status(diagnostic);return;}
#else
    char temp[4096];if(snprintf(temp,sizeof temp,"%s/.session-XXXXXX",directory)>=(int)sizeof temp)return;
    int fd=mkstemp(temp);if(fd<0){status("Cannot create mission input history");return;}
    unlink(temp);journal=fdopen(fd,"w+b");if(!journal){close(fd);return;}
#endif
    memset(journal_header,0,HEADER);memcpy(journal_header,"GPNDEMO2",8);write32(journal_header+8,2);
    write32(journal_header+28,LAYOUT);
    write32(journal_header+12,MEM8(0x509e88));write32(journal_header+16,MEM8(0x504fdd));
    write32(journal_header+20,MEM32(0x531938));write32(journal_header+24,MEM32(0x53193c));
    for(unsigned i=0;i<4;i++)write32(journal_header+64+4*i,MEM32(rules[i]));
    journal_raw=0;
}
#ifdef _WIN32
static char recording_stamp[40];
static unsigned recording_serial;
static int publish_recording(void){
    for(;;){
        /* Final publication, not an earlier existence check, decides ownership.
         * Another writer may publish while this clip is being recorded. Keep
         * the completed .part unchanged and retry only a final-name collision. */
        if(!gp_demo_storage_publish(partial,completed))return 0;
        if(errno!=EEXIST||++recording_serial>=10000)return -1;
        char name[96];snprintf(name,sizeof name,"mission-%02u-%s-%04u.gpd",
            read32(header+12)+1,recording_stamp,recording_serial);
        if(!path(completed,sizeof completed,name)){errno=ENAMETOOLONG;return -1;}
    }
}
#endif
static int open_recording(void){
#ifdef GP_DEMO_TOOLS_TEST_CLOCK
    extern time_t gp_demo_tools_test_time(void);
    time_t now=gp_demo_tools_test_time();
#else
    time_t now=time(NULL);
#endif
    struct tm tm;
#ifdef _WIN32
    if(gp_demo_storage_localtime(now,&tm))return 0;
#else
    if(!localtime_r(&now,&tm))return 0;
#endif
    char stamp[40];strftime(stamp,sizeof stamp,"%Y%m%d-%H%M%S",&tm);
    for(unsigned serial=0;serial<10000;serial++){
        char name[96];snprintf(name,sizeof name,"mission-%02u-%s-%04u.gpd",read32(header+12)+1,stamp,serial);
        if(!path(completed,sizeof completed,name)||snprintf(partial,sizeof partial,"%s.part",completed)>=(int)sizeof partial)return 0;
#ifdef _WIN32
        writer=gp_demo_storage_open_exclusive(partial,"w+b",0);
        if(!writer){if(errno==EEXIST)continue;return 0;}
        memcpy(recording_stamp,stamp,strlen(stamp)+1);recording_serial=serial;
#else
        if(access(completed,F_OK)==0)continue;
        int fd=open(partial,O_RDWR|O_CREAT|O_EXCL,0600);if(fd<0){if(errno==EEXIST)continue;return 0;}
        writer=fdopen(fd,"w+b");if(!writer){close(fd);unlink(partial);return 0;}
#endif
        return fwrite(header,1,HEADER,writer)==HEADER;
    }return 0;
}
int gp_demo_tools_record_start(void){
    if(mode){status("Stop the current demo first");return 0;}
    if(!mission()||!journal||!initial){sign("Wait for this mission to start before recording");return 0;}
    memcpy(header,journal_header,HEADER);version=2;header_size=HEADER;record_size=RECORD;
    clip_first=journal_count;clip_time=journal_time;end_time=clip_time;output_count=output_complete_count=0;output_complete_time=clip_time;
    write64(header+40,clip_first);write64(header+48,clip_time);
    if(!open_recording()){if(writer){fclose(writer);writer=NULL;}sign("Cannot create recording file");return 0;}
    if(fflush(journal)||fseeko(journal,0,SEEK_SET)){gp_demo_tools_record_close();return 0;}
    uint8_t buffer[RECORD*128];uint64_t remaining=journal_count;
    while(remaining){size_t n=remaining>128?128:(size_t)remaining;
        if(fread(buffer,RECORD,n,journal)!=n||fwrite(buffer,RECORD,n,writer)!=n){gp_demo_tools_record_close();sign("Cannot preserve mission input history");return 0;}
        output_count+=n;remaining-=n;
    }
    if(fseeko(journal,0,SEEK_END)){gp_demo_tools_record_close();return 0;}
    output_complete_count=output_count;
    mode=1;sign("Recording");return 1;
}
void gp_demo_tools_record_open(void){/* Old hidden state9 is not used by native recording. */}
/* The mission-end menu holds the pause flag as well. Nothing after it belongs to the recording. */
static int mission_over(void){return MEM32(0x532494)&&MEM32(0x532464)==2;}
static int capture(uint8_t record[RECORD]){
    if(mode==2||!journal||mission_over()||gp_camera_tools_timestopped())return 0;
    memset(record,0,RECORD);write32(record+8,MEM16(0x5095b4)|(uint32_t)MEM16(0x5095b6)<<16);
    write32(record+12,(uint32_t)gp_controls_strafe_record_direction());
    write32(record+16,MEM32(0x50b030));write32(record+20,MEM32(0x50b034));
    for(unsigned i=0;i<17;i++)write32(record+40+i*4,MEM32(0x531274+i*4));
    for(unsigned i=0;i<4;i++)write32(record+108+i*4,MEM32(rules[i]));
    /* Traffic spawning consumes the preceding render camera. Keep that
     * semantic input independent of seek speed and the spectator's view. */
    memcpy(record+128,hle_ptr(0x53b8bc),30);
    memcpy(record+172,hle_ptr(0x509464),12);
    write32(record+184,MEM32(0x531184));
    write32(record+188,MEM32(0x531184));
    /* The vehicle attachment update at 0x44658C reads the outer frame
     * phase before advancing the second RNG. A seek renders at another pace. */
    record[FRAME_PHASE]=MEM8(0x509ea0);
    record[STEP_PAUSED]=MEM32(0x532494)!=0;record[SLIDE_TIMER]=(uint8_t)gp_controls_strafe_record_timer();
    for(unsigned i=0;i<9;++i){write32(record+192+i*4,MEM32(view_words[i]));write32(record+228+i*4,MEM32(view_words[i]));}
    uint32_t target=MEM32(0x51dc18);
    write32(record+160,UINT32_MAX);write32(record+164,node_id(target));
    write32(record+168,target?MEM32(target+8):0);
    if(!initial){
        for(unsigned i=0;i<17;i++)write32(journal_header+96+i*4,MEM32(0x531274+i*4));
        write32(journal_header+80,MEM32(0x531184));initial=1;
    }
    return 1;
}
uint8_t gp_demo_tools_visibility(uint8_t current,unsigned site){
    if(!vis_scope||vis_bad)return current;
    if(site>=GP_DEMO_VISIBILITY_SITES){vis_bad=1;return current;}
    if(vis_scope==3){
        if(play_vis_cursor>=play_vis_count||(play_vis[play_vis_cursor]>>1)!=site){vis_bad=1;return current;}
        return (uint8_t)((current&0xfeu)|(play_vis[play_vis_cursor++]&1u));
    }
    uint32_t *size=vis_scope==1?&input_vis_count:vis_scope==4?&animation_vis_count:&scan_vis_count;
    uint8_t *data=vis_scope==1?input_vis:vis_scope==4?animation_vis:scan_vis;
    if(*size==MAX_VIS_QUERIES){vis_bad=1;return current;}
    data[(*size)++]=(uint8_t)(site<<1|(current&1u));return current;
}
/* The paused runner still dispatches input and due events every frame. Each such
 * step repeats the last one and changes nothing, unless the clock has moved or
 * drawing has queued an event (0x47A7DC runs its sorted list up to this time). */
static int step_due(void){
    uint32_t now=MEM32(0x509e90),node=MEM32(0x536214);
    if(!journal_count||now!=step_time)return 1;
    for(unsigned n=0;node&&node!=0x536218&&n<65536;node=MEM32(node),n++)
        if(MEM32(node+0x14))return MEM32(node+0x24)&&(int32_t)now>=(int32_t)MEM32(node+0x1c);
    return 0;
}
void gp_demo_tools_capture(void){
    have_input=capture(input);input_paused=have_input&&MEM32(0x532494);input_due=input_paused&&step_due();
    input_vis_count=0;vis_bad=0;vis_scope=have_input?1:0;
}
uint8_t gp_demo_tools_animation_visibility(uint32_t flags,uint8_t current,unsigned site){
    /* Replaying must not refresh transforms or consult current shadow settings:
     * old and new journals both own these three semantic decisions already. */
    if(vis_scope!=3&&site>=51&&site<GP_DEMO_VISIBILITY_SITES)
        current=gp_native_shadow_animation_visibility(flags,current);
    return gp_demo_tools_visibility(current,site);
}
void gp_demo_tools_simulation_begin(void){
    /* The pause menu runs after the capture, and may have resumed the mission. */
    if(have_input&&input_paused&&!MEM32(0x532494))have_input=capture(input);
    /* The step that enters the pause was captured in flight but is simulated paused. */
    if(have_input)input[STEP_PAUSED]=MEM32(0x532494)!=0;
    /* The action callback may have changed the original view on this very
     * step. Playback strips that display action but needs its simulation view. */
    if(have_input){
        write32(input+184,MEM32(0x531184));
        for(unsigned i=0;i<9;++i)write32(input+228+i*4,MEM32(view_words[i]));
    }
}
static int append_raw(uint8_t record[RECORD],uint32_t t,uint32_t mask){
    uint32_t delta=t-journal_raw;
    if(journal_count&&delta>0x80000000u){gp_demo_tools_mission_end();return 0;}
    journal_time+=delta;journal_raw=t;
    write32(record,t);write32(record+4,mask&~0x800u);write32(record+24,state_hash());write64(record+32,journal_time);
    if(fwrite(record,1,RECORD,journal)!=RECORD){status("Mission history storage failed; preserving recording");gp_demo_tools_record_close();close_journal();return 0;}
    journal_count++;
    if(mode==1&&writer){
        if(fwrite(record,1,RECORD,writer)!=RECORD){gp_demo_tools_record_close();status("Recording stopped after a storage error");return 1;}
        output_count++;end_time=journal_time;
    }
    return 1;
}
static void append_record(uint8_t record[RECORD],uint32_t t,uint32_t mask,const uint8_t *visibility,uint32_t visibility_count){
    if(mode==2||!journal||mission_over()||gp_camera_tools_timestopped())return;
    if(vis_bad){gp_demo_tools_record_close();close_journal();status("Recording stopped: visibility query limit exceeded");return;}
    /* Record only visibility decisions actually read by simulation. The
     * spatial render list also contains transient effects and has no stable
     * ordinal correspondence across different spectator render cadences. */
    for(uint32_t first=0;first<visibility_count;first+=VIS_CHUNK_BYTES){
            uint8_t event[RECORD]={0};write32(event+8,first);write32(event+12,visibility_count);write32(event+28,2);
            size_t chunk=visibility_count-first;if(chunk>VIS_CHUNK_BYTES)chunk=VIS_CHUNK_BYTES;
            memcpy(event+40,visibility+first,chunk);
            if(!append_raw(event,t,0))return;
    }
    if(append_raw(record,t,mask)&&mode==1&&writer){output_complete_count=output_count;output_complete_time=end_time;}
}
void gp_demo_tools_record_write(uint32_t t,uint32_t mask){
    vis_scope=0;
    if(!have_input)return;
    have_input=0;mask&=~0x800u;
    if(input_paused&&input[STEP_PAUSED]&&!input_due&&mask==step_mask)return;
    step_time=t;step_mask=mask;append_record(input,t,mask,input_vis,input_vis_count);
}
void gp_demo_tools_scan_begin(uint32_t mission_record,uint32_t time){
    scan_pending=mission_record&&capture(scan_input);scan_vis_count=0;vis_bad=0;vis_scope=scan_pending?2:0;
    if(!scan_pending)return;
    scan_time=time;write32(scan_input+28,1);write32(scan_input+160,MEM32(mission_record+4));
}
void gp_demo_tools_scan_end(void){
    vis_scope=0;
    if(!scan_pending)return;
    scan_pending=0;append_record(scan_input,scan_time,0,scan_vis,scan_vis_count);
}
/* The original outer-frame animation tick changes vehicle orientations later
 * read by traffic AI. Reproduce its recorded cadence, including during seeks. */
void gp_demo_tools_animation_begin(uint32_t time){
    /* The original tick returns at once while paused. */
    animation_pending=!MEM32(0x532494)&&capture(animation_input);animation_vis_count=0;vis_bad=0;
    vis_scope=animation_pending?4:0;
    if(animation_pending){animation_time=time;write32(animation_input+28,3);}
}
void gp_demo_tools_animation_end(void){
    vis_scope=0;
    if(!animation_pending)return;
    animation_pending=0;append_record(animation_input,animation_time,0,animation_vis,animation_vis_count);
}
void gp_demo_tools_record_close(void){
    if(!writer){if(mode==1)mode=0;return;}
    /* Steps taken on the pause screen can leave a clip that has no length. */
    int valid=output_complete_count>clip_first&&output_complete_time>clip_time;end_time=output_complete_time;
    write64(header+32,output_complete_count);write64(header+56,end_time);
    int ok=valid;
#ifdef _WIN32
    if(fflush(writer)||gp_demo_storage_truncate(writer,(unsigned long long)HEADER+output_complete_count*RECORD))ok=0;
    if(fseeko(writer,0,SEEK_SET)||fwrite(header,1,HEADER,writer)!=HEADER||fflush(writer)||gp_demo_storage_flush(writer))ok=0;
#else
    if(fflush(writer)||ftruncate(fileno(writer),(off_t)(HEADER+output_complete_count*RECORD)))ok=0;
    if(fseeko(writer,0,SEEK_SET)||fwrite(header,1,HEADER,writer)!=HEADER||fflush(writer)||fsync(fileno(writer)))ok=0;
#endif
    if(fclose(writer))ok=0;
    writer=NULL;if(mode==1)mode=0;
#ifdef _WIN32
    if(ok&&publish_recording())ok=0;
#else
    if(ok&&link(partial,completed))ok=0;
#endif
    if(ok){
#ifndef _WIN32
        /* Linux publishes a hard link. Windows already renamed the source:
         * deleting that old name again could remove another writer's new file. */
        remove_path(partial);
#endif
        char s[160];snprintf(s,sizeof s,"Saved recording - %.1f seconds",(double)(end_time-clip_time)/1000);sign(s);gp_demo_tools_refresh();}
    else if(!valid){remove_path(partial);sign("Recording stopped - nothing was recorded");}
    else sign("Recording kept as .part after storage failure");
}
/* World traversal lazily activates map effects at 0x47AEF2. These create
 * animation-list members read by the next simulation tick. Capture values
 * at the factory boundary so the spectator can draw at its own cadence. */
static int begin_world_effect(unsigned type,uint32_t origin,uint32_t descriptor){
    if(mode==2)return version!=2 || read32(header+28)<6;
    effect_pending=journal && initial && !mission_over();
    if(effect_pending){
        memset(world_effect,0,sizeof world_effect);
        write32(world_effect+28,type);
        memcpy(world_effect+EFFECT_POINTS,hle_ptr(origin),12);
        write32(world_effect+EFFECT_DESCRIPTOR,descriptor);
        write32(world_effect+EFFECT_CLOCK,MEM32(0x509e90));
        write32(world_effect+16,MEM32(0x50b030));
        write32(world_effect+20,MEM32(0x50b034));
        world_effect[FRAME_PHASE]=MEM8(0x509ea0);
    }
    return 1;
}
int gp_demo_tools_effect_begin(uint32_t origin,uint32_t position,uint32_t descriptor,
                               uint32_t axis,uint32_t angle){
    if(!begin_world_effect(EFFECT,origin,descriptor))return 0;
    if(effect_pending){
        memcpy(world_effect+EFFECT_POINTS+12,hle_ptr(position),12);
        write32(world_effect+EFFECT_AXIS,axis);
        write32(world_effect+EFFECT_ANGLE,angle);
    }
    return 1;
}
static uint32_t resource_lookup(uint32_t original,uint32_t value){
    uint32_t saved=g_eax;
    g_eax=value;
    uint32_t result=hle_call_guest(original,0,NULL);
    g_eax=saved;
    return result;
}
static int shape_id(uint32_t id){
    return id/8<sizeof demo_shape_ids && (demo_shape_ids[id/8] & (1u<<(id%8)));
}
int gp_demo_tools_linked_effect_begin(uint32_t origin,uint32_t shape,uint32_t descriptor,uint32_t segment){
    if(!begin_world_effect(LINKED_EFFECT,origin,descriptor))return 0;
    if(!effect_pending)return 1;
    uint32_t id=resource_lookup(0x471450,shape);
    if(!shape_id(id) || resource_lookup(0x4714b4,id)!=shape){
        gp_demo_tools_record_close();close_journal();effect_pending=0;
        status("Mission history stopped: unrecognized world effect model");return 1;
    }
    write32(world_effect+LINK_SHAPE,id);
    write32(world_effect+LINK_ROTATION,MEM32(0x53613c));
    memcpy(world_effect+LINK_SEGMENT,hle_ptr(segment),28);
    return 1;
}
void gp_demo_tools_effect_end(void){
    if(!effect_pending)return;
    effect_pending=0;
    if(append_raw(world_effect,journal_raw,0) && mode==1 && writer){
        output_complete_count=output_count;
        output_complete_time=end_time;
    }
}
static int replay_world_effect(const uint8_t record[RECORD]){
    int linked=read32(record+28)==LINKED_EFFECT;
    uint32_t slot=linked?resource_lookup(0x4714b4,read32(record+LINK_SHAPE)):0;
    if(linked && !slot)return 0;
    uint32_t saved_rotation=MEM32(0x53613c);
    uint32_t saved_raw_clock=raw_clock;
    uint32_t saved_outer_clock=MEM32(0x50afe0);
    uint32_t saved[4]={g_eax,g_edx,g_ebx,g_ecx};
    uint32_t old_clock=MEM32(0x509e90);
    uint8_t old_phase=MEM8(0x509ea0);
    uint32_t angle=read32(record+EFFECT_ANGLE);
    raw_clock=read32(record+EFFECT_CLOCK);
    MEM32(0x509e90)=MEM32(0x50afe0)=raw_clock;
    MEM32(0x50b034)=read32(record+20);
    MEM8(0x509ea0)=record[FRAME_PHASE];
    /* First eight bytes belong to the spectator input poll. Both source
     * vectors reside in playback-owned guest storage for the entire call. */
    g_eax=guest_buffer+8;g_edx=g_eax+12;
    memcpy(hle_ptr(g_eax),record+EFFECT_POINTS,24);
    g_ebx=read32(record+EFFECT_DESCRIPTOR);g_ecx=read32(record+EFFECT_AXIS);
    if(linked){
        uint32_t segment=guest_buffer+32;
        memcpy(hle_ptr(segment),record+LINK_SEGMENT,28);
        g_edx=slot;g_ecx=segment;
        MEM32(0x53613c)=read32(record+LINK_ROTATION);
        hle_call_guest(0x405a5c,0,NULL);
        MEM32(0x53613c)=saved_rotation;
    }else hle_call_guest(0x405f78,1,&angle);
    g_eax=saved[0];g_edx=saved[1];g_ebx=saved[2];g_ecx=saved[3];
    MEM8(0x509ea0)=old_phase;
    raw_clock=saved_raw_clock;
    MEM32(0x50afe0)=saved_outer_clock;
    MEM32(0x509e90)=old_clock;
    return 1;
}
static int read_record(uint64_t index,uint8_t out[RECORD]){
    if(!reader||index>=count||index>(uint64_t)(INT64_MAX-header_size)/record_size)return 0;
    memset(out,0,RECORD);
    if(fseeko(reader,(off_t)(header_size+index*record_size),SEEK_SET)||fread(out,1,record_size,reader)!=record_size)return 0;
    uint32_t type=version==2?read32(out+28):0;
    if(type!=2 && type!=EFFECT && type!=LINKED_EFFECT){int direction=(int32_t)read32(out+12);if(direction< -1||direction>1)return 0;}
    if(version==2){
        if(type==2){uint32_t first=read32(out+8),queries=read32(out+12);
            if(read32(out)!=read32(out+32)||!queries||queries>MAX_VIS_QUERIES||first%VIS_CHUNK_BYTES||first>=queries)return 0;
            unsigned chunk=queries-first;if(chunk>VIS_CHUNK_BYTES)chunk=VIS_CHUNK_BYTES;
            for(unsigned i=0;i<chunk;++i)if((out[40+i]>>1)>=GP_DEMO_VISIBILITY_SITES)return 0;
            return 1;
        }
        if(read32(header+28)>=6 && out[FRAME_PHASE]>1)return 0;
        if(read32(header+28)>=7 && type<=3 && (out[STEP_PAUSED]>1 ||
            (out[SLIDE_TIMER]>=GP_STRAFE_TIMER_END && out[SLIDE_TIMER]!=GP_STRAFE_TIMER_NONE)))return 0;
        if(type==LINKED_EFFECT)
            return read32(header+28)>=6 && read32(out)==read32(out+32) && shape_id(read32(out+LINK_SHAPE));
        if(type==EFFECT){
            uint32_t descriptor=read32(out+EFFECT_DESCRIPTOR);
            return read32(header+28)>=6 && read32(out)==read32(out+32)
                && read32(out+EFFECT_AXIS)==descriptor>>28
                && read32(out+EFFECT_ANGLE)<=UINT16_MAX;
        }
        uint32_t target=read32(out+164);
        if(read32(out)!=read32(out+32)||(type!=0&&type!=1&&type!=3)||read32(out+184)>7||read32(out+188)>7||(type==1&&(read32(out+160)&0x80000000u)))return 0;
        if(target!=UINT32_MAX&&(target&0x80000000u)&&(target&0x7fff0000u))return 0;
    }
    if(version==1)write64(out+32,read32(out));
    return 1;
}
int gp_demo_tools_play_start(unsigned index){
    if(mode){status("Stop the current demo first");return 0;}
    if(!mission()){status("Start the recorded mission before playback");return 0;}
    gp_demo_tools_refresh();if(index>=listed){status("No recording selected");return 0;}
    char p[4096];if(!path(p,sizeof p,names[index]))return 0;
    FILE *f=open_path(p,"rb");uint8_t h[HEADER];unsigned v;uint64_t n;
    if(!f||!file_header(f,h,&v,&n)){if(f)fclose(f);status("Invalid or incomplete recording");return 0;}
    if(read32(h+12)!=MEM8(0x509e88)||read32(h+16)!=MEM8(0x504fdd)||read32(h+20)!=MEM32(0x531938)||read32(h+24)!=MEM32(0x53193c)){
        fclose(f);status("Use the recorded mission, difficulty and display size first");return 0;
    }
    if(!guest_buffer){void *p=hle_alloc(60);if(!p){fclose(f);return 0;}guest_buffer=hle_va(p);}
    free_playback();reader=f;version=v;header_size=v==1?128:HEADER;record_size=v==1?32:RECORD;count=n;
    memcpy(header,h,HEADER);clip_first=v==1?0:read64(h+40);clip_time=v==1?0:read64(h+48);
    uint8_t last[RECORD];if(!read_record(count-1,last)||(v==2&&read32(last+28)==2)){free_playback();status("Invalid last demo record");return 0;}
    end_time=read64(last+32);if(end_time<clip_time||(v==2&&end_time!=read64(h+56))){free_playback();status("Invalid demo duration");return 0;}
    gp_film_start(f,end_time-clip_time);
    snapshot();mode=2;restarting=1;restart_paused=0;elapsed=cursor=0;target_time=clip_time;seeking=1;divergences=0;at_end=play_failed=0;
    MEM32(0x531a0c)=1;MEM32(0x509e60)=0;MEM32(0x532494)=MEM32(0x532468)=0;MEM32(0x531940)=10;
    gp_camera_tools_playback(1);gp_demo_bar_reset();status("Loading recording");return 1;
}
uint32_t gp_demo_tools_play_buffer(void){return mode==2?guest_buffer:0;}
void gp_demo_tools_restart(void){
    if(mode==2){
        virtual_clock=0;cursor=elapsed=0;next_ready=0;at_end=play_failed=0;restarting=0;last_host=hle_ticks_ms();replay_frame_phase=0;
        play_vis_ready=1;play_vis_count=play_vis_next=play_vis_cursor=0;vis_scope=vis_bad=0;
        MEM32(0x5324b0)=MEM32(0x5324b4)=0;MEM32(0x531a0c)=1;gp_controls_strafe_menu();
        if(version==2)for(unsigned i=0;i<4;i++)MEM32(rules[i])=read32(header+64+i*4);
        gp_demo_tools_set_paused(restart_paused);
        return;
    }
    gp_demo_tools_record_close();start_journal();
}
void gp_demo_tools_seek_ms64(uint64_t time){
    if(mode!=2)return;
    uint64_t duration=gp_demo_tools_duration_ms64();if(time>duration)time=duration;
    target_time=clip_time+time;seeking=1;at_end=0;last_host=hle_ticks_ms();
    if((play_failed||target_time<elapsed)&&!restarting){restart_paused=gp_demo_tools_paused();restarting=1;virtual_clock=0;MEM32(0x532494)=0;MEM32(0x531940)=2;status("Rebuilding recorded mission state");}
}
int gp_demo_tools_clock(uint32_t *time){if(mode!=2||!virtual_clock)return 0;*time=raw_clock;return 1;}
void gp_demo_tools_hotkeys(const uint8_t keys[256],int focused,unsigned generation){
    int edge=hot_seen&&hot_focus&&focused&&hot_generation==generation&&(keys[0x13]&0x80)&&!(hot_previous[0x13]&0x80);
    memcpy(hot_previous,keys,256);hot_seen=1;hot_focus=focused;hot_generation=generation;
    if(edge&&mode!=2&&!MEM32(0x532494)&&mission()){if(mode==1)gp_demo_tools_stop();else gp_demo_tools_record_start();}
}
void gp_demo_tools_live_input(uint32_t output,const uint8_t keys[256],const struct gp_input_sample *sample,int focused,unsigned generation){
    uint8_t camera_keys[256];memcpy(camera_keys,keys,256);struct gp_input_sample look=*sample;
    int owns=gp_demo_bar_input(keys,sample,focused,generation);
    if(owns){memset(camera_keys,0,256);look.x=look.y=look.wheel=0;look.buttons=0;}
    else {unsigned filtered[]={0x25,0x23,0xcb,0xcd,0xc7,0xcf};for(unsigned i=0;i<6;i++)camera_keys[filtered[i]]=0;}
    uint32_t mask=0;gp_camera_tools_input(&mask,camera_keys,&look,focused,generation);
    if(focused&&(keys[1]&0x80))gp_demo_tools_stop();
    MEM32(output)=MEM32(0x50b028)=0;
}
int gp_demo_tools_input(uint32_t output){
    if(mode==2&&live_poll)return 0;
    if(mode!=2&&!MEM32(0x509e64))return 0;
    uint8_t keys[256];unsigned buttons=0,generation;int focused;gp_input_snapshot(keys,&buttons,&focused,&generation);
    MEM32(output)=MEM32(0x50b028)=focused&&(keys[1]&0x80)?0x800:0;return 1;
}
static void guest_call(uint32_t fn,uint32_t arg){uint32_t saved=g_eax;g_eax=arg;hle_call_guest(fn,0,NULL);g_eax=saved;}
static void guest_call2(uint32_t fn,uint32_t arg,uint32_t second){
    uint32_t saved_eax=g_eax,saved_edx=g_edx;g_eax=arg;g_edx=second;hle_call_guest(fn,0,NULL);g_eax=saved_eax;g_edx=saved_edx;
}
int gp_demo_tools_frame(void){
    gp_attract_log_frame();
    if(mode!=2)return 0;
    if(restarting)return 1;
    /* The original keyboard/mouse poll runs once, with modern aircraft writes
     * redirected into spectator controls. Catch-up steps never poll again. */
    live_poll=1;guest_call(MEM32(0x5324a0),guest_buffer);live_poll=0;
    if(MEM32(0x531940)||restarting)return 1;
    if(play_failed){gp_demo_tools_set_paused(1);return 1;}
    unsigned now=hle_ticks_ms(),delta=now-last_host;last_host=now;
    if(!virtual_clock){virtual_clock=1;raw_clock=0;delta=0;}
    /* Reconstruct the marked start through the ordinary loading path first.
     * Mission handover needs the intervening draws before input begins. */
    const GPFilmRow *film=seeking?NULL:gp_film_target();
    if(film)target_time=clip_time+film->ms;
    else if(!seeking&&!gp_demo_tools_paused()&&!at_end){
        uint64_t remaining=end_time>target_time?end_time-target_time:0;target_time+=delta>remaining?remaining:delta;
    }
    if(!seeking&&gp_demo_tools_paused())return 1;
    unsigned budget=1024,start=hle_ticks_ms();
    while(cursor<count&&(film||budget--)){
        if(!next_ready){if(!read_record(cursor,next_record)){seeking=0;status("Recording stopped at an invalid record");gp_demo_tools_set_paused(1);return 1;}next_ready=1;}
        uint64_t t=read64(next_record+32);
        if((!cursor&&t!=read32(next_record))||(cursor&&(t<elapsed||t-elapsed>0x80000000u))||t>end_time){seeking=0;status("Recording timestamps are invalid");gp_demo_tools_set_paused(1);return 1;}
        if(t>target_time)break;
        uint32_t scan_node=0,target_node=0,type=version==2?read32(next_record+28):0;
        if(type==2){
            uint32_t first=read32(next_record+8),queries=read32(next_record+12);
            if(!first&&play_vis_ready&&!play_vis_count){play_vis_count=queries;play_vis_next=0;play_vis_ready=0;}
            if(play_vis_ready||first!=play_vis_next||queries!=play_vis_count){
                seeking=0;status("Recording stopped: incomplete visibility input");gp_demo_tools_set_paused(1);return 1;
            }
            uint32_t chunk=queries-first;if(chunk>VIS_CHUNK_BYTES)chunk=VIS_CHUNK_BYTES;
            memcpy(play_vis+first,next_record+40,chunk);play_vis_next=first+chunk;play_vis_ready=play_vis_next==queries;
            elapsed=t;cursor++;next_ready=0;continue;
        }
        if(type==EFFECT || type==LINKED_EFFECT){
            if(!play_vis_ready || play_vis_count){
                seeking=0;play_failed=1;status("Recording stopped: incomplete visibility input");gp_demo_tools_set_paused(1);return 1;
            }
            if(!replay_world_effect(next_record)){
                seeking=0;play_failed=1;status("Recording stopped: world effect model is unavailable");gp_demo_tools_set_paused(1);return 1;
            }
            if(read32(next_record+24)!=state_hash() && divergences++<3)
                fprintf(stderr,"[demo] World effect state differs at step %" PRIu64 "\n",cursor);
            elapsed=t;cursor++;next_ready=0;continue;
        }
        if(version==2){
            if(!play_vis_ready){
                seeking=0;status("Recording stopped: incomplete visibility input");gp_demo_tools_set_paused(1);return 1;
            }
            uint32_t target_id=read32(next_record+164);
            if(target_id!=UINT32_MAX)target_node=find_scan_node(target_id);
            if(type==1)scan_node=find_scan_node(read32(next_record+160));
            if((target_id!=UINT32_MAX&&!target_node)||(type==1&&!scan_node)){
                seeking=0;status("Recording stopped: mission scan target is unavailable");gp_demo_tools_set_paused(1);return 1;
            }
        }
        raw_clock=read32(next_record);MEM32(0x509e90)=raw_clock;MEM32(0x50afe0)=raw_clock;
        uint32_t pre_random[2]={MEM32(0x50b030),MEM32(0x50b034)};
        uint8_t spectator_phase=MEM8(0x509ea0);
        uint32_t spectator_view=MEM32(0x531184);
        uint32_t spectator_words[9];
        for(unsigned i=0;i<9;++i)spectator_words[i]=MEM32(view_words[i]);
        uint8_t spectator_camera[42];
        memcpy(spectator_camera,hle_ptr(0x53b8bc),30);memcpy(spectator_camera+30,hle_ptr(0x509464),12);
        uint32_t angles=read32(next_record+8);MEM16(0x5095b4)=(uint16_t)angles;MEM16(0x5095b6)=(uint16_t)(angles>>16);
        if(version==2){
            for(unsigned i=0;i<17;i++)MEM32(0x531274+i*4)=read32(next_record+40+i*4);
            for(unsigned i=0;i<4;i++)MEM32(rules[i])=read32(next_record+108+i*4);
            memcpy(hle_ptr(0x53b8bc),next_record+128,30);
            memcpy(hle_ptr(0x509464),next_record+172,12);
            MEM32(0x531184)=read32(next_record+188);
            for(unsigned i=0;i<9;++i)MEM32(view_words[i])=read32(next_record+192+i*4);
            /* The visual RNG is also used by simulation; spectator rendering
             * has a different cadence. Its recorded pre-state is an input. */
            MEM32(0x50b034)=read32(next_record+20);
            if(read32(header+28)>=6)
                replay_frame_phase=next_record[FRAME_PHASE];
            else if(type==3)
                replay_frame_phase^=1;
            MEM8(0x509ea0)=replay_frame_phase;
            MEM32(0x51dc18)=target_node;if(target_node)MEM32(target_node+8)=read32(next_record+168);
        }
        else if(!cursor)for(unsigned i=0;i<17;i++)MEM32(0x531274+i*4)=read32(header+32+i*4);
        int layout7=version==2&&read32(header+28)>=7,step_paused=layout7&&next_record[STEP_PAUSED];
        uint32_t spectator_pause=MEM32(0x532494);
        if(layout7&&type==0)gp_controls_strafe_replay_timer(next_record[SLIDE_TIMER]);
        /* The player's aircraft stands still in a step that was simulated paused. */
        if(step_paused)MEM32(0x532494)=1;
        gp_controls_strafe_replay_direction((int32_t)read32(next_record+12));
        uint32_t mask=read32(next_record+4)&~(0x800u|0x2000u);MEM32(0x50b028)=mask;
        vis_scope=version==2?3:0;vis_bad=0;play_vis_cursor=0;
        if(type==1){
            uint32_t mission_record=mission_record_for_node(scan_node);
            MEM32(0x53177c)=UINT32_MAX;guest_call(0x46daf8,scan_node);guest_call2(0x464238,mission_record,raw_clock);
        }else if(type==3){
            guest_call(0x402038,raw_clock);
        }else{
            if(MEM8(0x5324ac)&1)guest_call(MEM32(0x5324a4),mask);
            /* Automatic intro/view transitions also occur in the action
             * callback. Restore its recorded result before simulation. */
            if(version==2){
                MEM32(0x531184)=read32(next_record+184);
                for(unsigned i=0;i<9;++i)MEM32(view_words[i])=read32(next_record+228+i*4);
            }
            guest_call(0x47a7dc,raw_clock);
        }
        vis_scope=0;
        if(step_paused)MEM32(0x532494)=spectator_pause;
        /* Rendering may choose another view and camera. Simulation uses the
         * recorded inputs above, then returns these globals to the spectator. */
        MEM8(0x509ea0)=spectator_phase;
        MEM32(0x531184)=spectator_view;
        for(unsigned i=0;i<9;++i)MEM32(view_words[i])=spectator_words[i];
        memcpy(hle_ptr(0x53b8bc),spectator_camera,30);memcpy(hle_ptr(0x509464),spectator_camera+30,12);
        if(vis_bad||play_vis_cursor!=play_vis_count){
            fprintf(stderr,"[demo] Visibility query sequence differs at step %" PRIu64 ", time %u (%u of %u queries)\n",cursor,raw_clock,play_vis_cursor,play_vis_count);
            seeking=0;play_failed=1;status("Recording stopped: visibility input does not match simulation");gp_demo_tools_set_paused(1);return 1;
        }
        play_vis_count=play_vis_next=play_vis_cursor=0;play_vis_ready=1;
        if(read32(next_record+24)!=state_hash()&&divergences++<3)fprintf(stderr,"[demo] Replay state differs at step %" PRIu64 ", time %u, pre-random %08x/%08x expected %08x/%08x, post-random %08x/%08x\n",cursor,raw_clock,pre_random[0],pre_random[1],read32(next_record+16),read32(next_record+20),MEM32(0x50b030),MEM32(0x50b034));
        elapsed=t;cursor++;next_ready=0;
        if(MEM32(0x531940))break;
        if(!film&&hle_ticks_ms()-start>=8)break;
    }
    if(film){
        uint32_t player=MEM32(0x531314),root=player?MEM32(player+0x2c):0;
        if(!root || elapsed<clip_time)gp_film_fail("no aircraft at requested time");
        gp_film_ready(elapsed-clip_time,divergences,hle_ptr(root+0x68));
        gp_camera_tools_film_lens(gp_film_lens());
    }
    if(seeking&&((next_ready&&read64(next_record+32)>target_time)||cursor==count)){
        seeking=0;status(divergences?"Playback ready - simulation differences detected":"Playback ready");last_host=hle_ticks_ms();
    }
    if(cursor==count&&!at_end){at_end=1;seeking=0;gp_demo_tools_set_paused(1);status(divergences?"End of recording - simulation differences detected":"End of recording");}
    return 1;
}
/* Retained original shipped-demo cursor bounds; native files stream in frame(). */
int gp_demo_tools_next(uint32_t buffer){gp_attract_log_buffer(buffer);unsigned offset=MEM32(0x5324b0);
    if(offset>32760||(offset&7)){MEM32(0x5324b4)=1;MEM32(0x531940)=12;return 0;}return 1;
}
void gp_demo_tools_replay_step(void){gp_attract_log_record();}
void gp_demo_tools_after_step(void){gp_attract_log_step();}
void gp_demo_tools_play_end(void){
    if(mode!=2)return;
    if(gp_film_requested())gp_camera_tools_film_lens(0);
    mode=0;virtual_clock=0;MEM32(0x509e68)=0;free_playback();gp_controls_strafe_menu();gp_demo_bar_reset();gp_camera_tools_playback(0);
    if(isolation)for(unsigned i=1;i<8;i++)MEM32(saved_addresses[i])=saved_values[i];
}
void gp_demo_tools_stop(void){
    if(mode==1)gp_demo_tools_record_close();
    else if(mode==2){restarting=0;MEM32(0x5324b4)=1;MEM32(0x531940)=12;status("Playback stopped");}
}
void gp_demo_tools_mission_end(void){
    if(mode==1)gp_demo_tools_record_close();
    close_journal();
    if(mode==2&&!restarting)MEM32(0x531940)=12;
    /* Native playback retains its reader across restart/rewind. OEM state12
     * calls play_end after teardown; ordinary mission closes retain no journal. */
}
void gp_demo_tools_frontend(void){
    gp_demo_tools_mission_end();if(mode==2)gp_demo_tools_play_end();
    if(isolation){for(unsigned i=0;i<8;i++)MEM32(saved_addresses[i])=saved_values[i];
        memcpy(hle_ptr(0x531274),saved_ammo,sizeof saved_ammo);MEM8(0x509e88)=saved_mission+1;
        MEM8(0x50506f)=saved_continuation;MEM8(0x504fdd)=saved_difficulty;isolation=0;}
}
void gp_demo_tools_shutdown(void){gp_demo_tools_record_close();close_journal();free_playback();mode=0;}
