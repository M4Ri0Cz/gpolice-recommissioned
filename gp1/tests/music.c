/* Synthetic adapter tests. Most SDL queue timing is controlled deterministically;
 * the final phase sends actual PCM through SDL's hardware-free dummy device.
 * No proprietary samples/files, Windows game or system audio are used. */
#include "host.h"
#include "win32hle.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
static int observed_queue(SDL_AudioDeviceID,const void *,Uint32);
static Uint32 observed_size(SDL_AudioDeviceID);
static void observed_clear(SDL_AudioDeviceID);
static void observed_pause(SDL_AudioDeviceID,int);
static void observed_message(uint32_t,uint32_t,uint32_t,uint32_t);
#define SDL_QueueAudio observed_queue
#define SDL_GetQueuedAudioSize observed_size
#define SDL_ClearQueuedAudio observed_clear
#define SDL_PauseAudioDevice observed_pause
#define hle_post_message observed_message
#include "../src/music.c"
#undef SDL_QueueAudio
#undef SDL_GetQueuedAudioSize
#undef SDL_ClearQueuedAudio
#undef SDL_PauseAudioDevice
#undef hle_post_message
#if !defined(GP_MUSIC_ORIGINAL_TEST) && !defined(GP_MUSIC_STARTUP_ORIGINAL)
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
#else
uint32_t gp_load_snapshot(const char *path);
#endif
static int real_audio,unpauses;
static uint32_t queued,capture_n;
static unsigned char capture[4*1024*1024];
static struct {uint32_t hwnd,reason;} messages[64];static unsigned message_n;
static int observed_queue(SDL_AudioDeviceID d,const void *data,Uint32 n){
 assert(!(n%4));uint32_t keep=n;if(keep>sizeof capture-capture_n)keep=sizeof capture-capture_n;
 memcpy(capture+capture_n,data,keep);capture_n+=keep;queued+=n;
 return real_audio?SDL_QueueAudio(d,data,n):0;
}
static Uint32 observed_size(SDL_AudioDeviceID d){return real_audio?SDL_GetQueuedAudioSize(d):queued;}
static void observed_clear(SDL_AudioDeviceID d){queued=capture_n=0;SDL_ClearQueuedAudio(d);}
static void observed_pause(SDL_AudioDeviceID d,int pause){if(!pause)unpauses++;SDL_PauseAudioDevice(d,real_audio?pause:1);}
static void observed_message(uint32_t hwnd,uint32_t msg,uint32_t reason,uint32_t id){assert(msg==0x3b9 && id==CDID && message_n<64);messages[message_n].hwnd=hwnd;messages[message_n++].reason=reason;}
static uint32_t p;
static uint32_t command(uint32_t msg,uint32_t flags){uint32_t a[]={msg==0x803?0:CDID,msg,flags,p};return hle_call_guest(hle_resolve("mciSendCommandA"),4,a);}
static struct {uint32_t parameter,started,finished;int replace;} concurrent;
static void *interrupt_wait(void *unused){
 (void)unused;SDL_Delay(20);concurrent.started=SDL_GetTicks();
 uint32_t args[]={CDID,concurrent.replace?0x806:0x804,concurrent.replace?13:0,concurrent.parameter};
 assert(!hle_call_guest(hle_resolve("mciSendCommandA"),4,args));
 if(concurrent.replace){args[1]=0x809;args[2]=0;assert(!hle_call_guest(hle_resolve("mciSendCommandA"),4,args));}
 concurrent.finished=SDL_GetTicks();return NULL;
}
static uint32_t status(uint32_t item,uint32_t flags,uint32_t tr){MEM32(p+8)=item;MEM32(p+12)=tr;assert(!command(0x814,0x100|flags));return MEM32(p+4);}
static uint32_t range(uint32_t from,uint32_t to,uint32_t flags){MEM32(p)=123;MEM32(p+4)=from;MEM32(p+8)=to;return command(0x806,flags);}
static void set_format(uint32_t format){MEM32(p+4)=format;assert(!command(0x80d,0x400));}
static void set_volume(uint32_t v){uint32_t a[]={0,v};assert(!hle_call_guest(hle_resolve("auxSetVolume"),2,a));}
static void synth(int tr,uint32_t frame,int16_t l,int16_t r){int16_t *s=(int16_t*)(track[tr].pcm+frame*2352);for(int i=0;i<588;i++){s[i*2]=l;s[i*2+1]=r;}}
#ifdef GP_MUSIC_STARTUP_ORIGINAL
static struct { uint32_t from,to,flags,result,format,caller; unsigned count; } startup_call;
static void observed_mci_command(void){
 uint32_t msg=A32(1),flags=A32(2),arg=A32(3),caller=MEM32(g_esp);
 uint32_t from=msg==0x806?MEM32(arg+4):0,to=msg==0x806?MEM32(arg+8):0;
 int format=time_format;
 music_send();
 if(msg==0x806){startup_call.from=from;startup_call.to=to;startup_call.flags=flags;
  startup_call.result=g_eax;startup_call.format=(uint32_t)format;startup_call.caller=caller;startup_call.count++;}
}
#endif
static void startup_range_regression(void){
#ifdef GP_MUSIC_STARTUP_ORIGINAL
 /* Execute original initializer, then pause/close before a song was selected.
  * The original getter supplies zero; the initializer supplies track -1. */
 assert(!hle_call_guest(0x4126d0,0,NULL));
 assert(MEM32(0x52c358)==0xffffffffu && MEM32(0x52c350)==0 && MEM32(0x52c344)==0);
 assert(!hle_call_guest(0x412894,0,NULL));
 assert(!opened && MEM32(0x500600)==1 && MEM32(0x52c344)==0);
 startup_call.count=0;
 assert(!hle_call_guest(0x4128b0,0,NULL));
 assert(startup_call.count==1 && startup_call.from==0 && startup_call.to==255);
 assert(startup_call.flags==12 && startup_call.format==10 && startup_call.result==282);
 assert(startup_call.caller==RECOMP_RETADDR); /* Lifted calls use a return cookie. */
 fprintf(stderr,"startup OEM post-state: state=%u movie-pause=%u depth=%u\n",MEM32(0x52c354),MEM32(0x500600),MEM32(0x500604));
 assert(MEM32(0x52c354)==0xffffffffu && MEM32(0x500600)==0 && !MEM32(0x500604));
 /* The original checks MCI_PLAY failure and keeps its no-song state. */
 assert(opened && !dev && !queued && !notify && !message_n);
 printf("startup OEM resume: hash-pinned callsite=00412CB2 flags=%x format=%u from=%u to=%u result=%u; no PCM/device/notify\n",
  startup_call.flags,startup_call.format,startup_call.from,startup_call.to,startup_call.result);
#else
 MEM32(p+8)=516;assert(!command(0x803,0x3000));set_format(10);
 assert(range(0,255,12)==282 && !dev && !queued && !notify && !message_n);
#endif
 /* Rejecting the invalid request must not poison an existing valid queue. */
 set_format(10);assert(!range(tmsf(2,0),tmsf(2,3*2352),13));
 queued-=2352;assert(!command(0x809,0));
 uint32_t old_position=status(2,0,0),old_queue=queued,old_capture=capture_n;
 uint64_t old_generation=play_generation;unsigned old_messages=message_n;int old_unpauses=unpauses;
 assert(range(0,255,12)==282 && range(tmsf(2,0),255,12)==282);
 assert(status(2,0,0)==old_position && queued==old_queue && capture_n==old_capture);
 assert(paused && notify==123 && play_generation==old_generation && message_n==old_messages && unpauses==old_unpauses);
 assert(!command(0x804,0));message_n=0;
 puts("startup range: strict zero/255 rejection preserves paused queue, position, generation and notification; valid playback recovers");
}
static void inspect_toc(void){
#ifdef GP_MUSIC_ORIGINAL_TEST
 /* Real lifted OEM code, including its track-length validation and imports. */
 MEM32(0x52C35C)=CDID;
 assert(!hle_call_guest(0x412ff0,0,NULL));
 assert(MEM32(0x52C364)==0);
 for(int tr=1;tr<=11;tr++)assert(MEM32(0x52C25C+tr*16)==disc_start(tr));
#else
 gp_music_toc_scope scope=gp_music_toc_begin();
 set_format(2);
 for(int tr=1;tr<=11;tr++)assert(status(2,0x10,tr)==msf(disc_start(tr)));
 gp_music_toc_end(scope);
#endif
}
/* Consume arbitrarily long synthetic playback through the bounded feeder. */
static void consume(uint32_t bytes){
 while(bytes){uint32_t n=bytes<queued?bytes:queued;assert(n);queued-=n;bytes-=n;gp_music_poll();assert(queued<=MUSIC_QUEUE_BYTES);}
}
static void toc_resume_regression(void){
 /* The actual ending failure was track 3 at +15 seconds, ending at 30:01.
  * Fill every remaining sample differently from the start of the track. */
 const uint32_t consumed=15*75*2352,finish=(30*75+1)*2352;
 for(uint32_t frame=15*75;frame<track[3].bytes/2352;frame++)synth(3,frame,(int16_t)frame,-(int16_t)frame);
 set_format(10);assert(!range(tmsf(3,0),tmsf(3,finish),12));
 consume(consumed);uint32_t remaining=queued;int unpaused_before=unpauses;
 inspect_toc();
#ifdef GP_MUSIC_EXPECT_FORMAT_LEAK
 /* Negative control uses the exact uncorrected original reader. */
 assert(status(6,0,0)==2 && queued==remaining && unpauses==unpaused_before);
 assert(status(2,0,0)==0x000b1b39);
 MEM32(0x52C340)=1;MEM32(0x500604)=0;MEM32(0x52C354)=1;
 MEM32(0x52C350)=msf(finish/2352);MEM32(0x52C358)=3;
 assert(!hle_call_guest(0x412894,0,NULL));
 assert(MEM32(0x52C344)==0x000b1b39 && !opened && !dev);
 assert(!hle_call_guest(0x4128b0,0,NULL));
 assert(MEM32(0x52C354)==0xffffffffu && opened && queued==0);
 puts("music: negative control reproduced original MSF cache and rejected TMSF resume");
 return;
#endif
 assert(status(6,0,0)==10 && queued==remaining && unpauses==unpaused_before);
 uint32_t saved=status(2,0,0);assert(saved==0x000f0003);
#ifdef GP_MUSIC_ORIGINAL_TEST
 /* Seed only the documented pre-pause game state in this isolated fixture.
  * The actual OEM pause routine caches position, stops and closes; reopen
  * selects TMSF, constructs the end word, and resumes through its own code. */
 MEM32(0x52C340)=1;MEM32(0x500604)=0;MEM32(0x52C354)=1;
 MEM32(0x52C350)=msf(finish/2352);MEM32(0x52C358)=3;
 assert(!hle_call_guest(0x412894,0,NULL));
 assert(MEM32(0x52C344)==saved && !opened && !dev);
 assert(MEM32(0x500600)==1 && MEM32(0x52C354)==2);
 assert(!hle_call_guest(0x4128b0,0,NULL));
 assert(MEM32(0x52C354)==1 && MEM32(0x500600)==0);
#else
 assert(!command(0x809,0));assert(status(2,0,0)==saved);
 assert(!command(0x804,0));MEM32(p+8)=516;assert(!command(0x803,0x3000));
 set_format(10);assert(!range(saved,tmsf(3,finish),12));
#endif
 assert(status(2,0,0)==saved && queued==remaining && current==3 && last==3);
 assert(initial==consumed && endpoint==finish && capture_n==remaining);
 uint32_t audio_remaining=track[3].bytes-consumed;
 if(audio_remaining>remaining)audio_remaining=remaining;
 assert(!memcmp(capture,track[3].pcm+consumed,audio_remaining));
 for(uint32_t i=audio_remaining;i<remaining;i++)assert(capture[i]==0);
 /* The fix must not relax MCI parsing to reinterpret malformed TMSF as MSF. */
 assert(msf(disc_start(3)+15*75)==0x000b1b39);
 assert(range(0x000b1b39,0x011e0003,12)==282);
 assert(range(0,0x011e0003,12)==282);
 assert(range(12,0x011e0003,12)==282);
 assert(queued==remaining && status(2,0,0)==saved);
 /* Caller-selected MSF remains MSF. Closed/reopened device tokens are stale. */
 set_format(2);inspect_toc();assert(status(6,0,0)==2);
 set_format(10);gp_music_toc_scope stale=gp_music_toc_begin();
 assert(!command(0x804,0));gp_music_toc_end(stale);assert(!opened);
 gp_music_toc_scope closed=gp_music_toc_begin();
 MEM32(p+8)=516;assert(!command(0x803,0x3000));
 gp_music_toc_end(stale);gp_music_toc_end(closed);assert(status(6,0,0)==2);
 /* A nested reader restores each caller's format in stack order. */
 set_format(10);gp_music_toc_scope outer=gp_music_toc_begin();set_format(2);
 gp_music_toc_scope inner=gp_music_toc_begin();set_format(10);
 gp_music_toc_end(inner);assert(status(6,0,0)==2);
 gp_music_toc_end(outer);assert(status(6,0,0)==10);
 puts("music: TOC scope preserves track 3 +15s through close/reopen; exact remaining PCM and strict invalid TMSF rejection passed");
}
static void mapped_wave_contract(void){
 /* A valid tiny PCM WAV, including an odd unknown chunk and padding. */
 unsigned char bytes[60]={'R','I','F','F',52,0,0,0,'W','A','V','E','J','U','N','K',1,0,0,0,7,0,
  'f','m','t',' ',16,0,0,0,1,0,2,0,0x44,0xac,0,0,0x10,0xb1,2,0,4,0,16,0,
  'd','a','t','a',4,0,0,0,1,0,255,255,0,0};
 bytes[4]=50; /* RIFF payload ends before two spare bytes. */
 const unsigned char *pcm;uint32_t count;
 assert(wave_pcm(bytes,sizeof bytes,&pcm,&count)&&count==4&&gp_readonly_sample(pcm)==1&&gp_readonly_sample(pcm+2)==-1);
 assert(!wave_pcm(bytes,57,&pcm,&count));bytes[50]=255;assert(!wave_pcm(bytes,sizeof bytes,&pcm,&count));bytes[50]=4;
 bytes[32]=1;assert(!wave_pcm(bytes,sizeof bytes,&pcm,&count));bytes[32]=2;
 const char *temp=getenv("TMPDIR");if(!temp||!*temp)temp=".";
 char path[4096];int path_n=snprintf(path,sizeof path,"%s/gp-readonly-XXXXXX",temp);assert(path_n>0&&(size_t)path_n<sizeof path);
 int fd=mkstemp(path);assert(fd>=0);
#ifdef _WIN32
 assert(_setmode(fd,_O_BINARY)>=0);
#endif
 assert(write(fd,bytes,sizeof bytes)==sizeof bytes);close(fd);gp_readonly_file f={0};
 assert(gp_readonly_open(&f,path)&&f.size==sizeof bytes&&!memcmp(f.data,bytes,sizeof bytes));
 assert(!gp_readonly_open(&f,"/no/such/audio/file")&&f.data);gp_readonly_close(&f);gp_readonly_close(&f);assert(!f.data&&!f.size);unlink(path);
}
int main(int argc,char **argv){
 mapped_wave_contract();
 assert(!SDL_setenv("SDL_AUDIODRIVER","dummy",1));assert(!SDL_setenv("SDL_VIDEODRIVER","dummy",1));
#ifdef GP_MUSIC_STARTUP_ORIGINAL
 static const win32hle_shim observed[]={{"mciSendCommandA",observed_mci_command},{NULL,NULL}};
 win32hle_register(observed);
#endif
 gp_register_music();recomp_host_init();p=hle_va(hle_alloc(32));
#if defined(GP_MUSIC_ORIGINAL_TEST) || defined(GP_MUSIC_STARTUP_ORIGINAL)
 assert(argc==2 && gp_load_snapshot(argv[1]));
#else
 (void)argc;(void)argv;
#endif
 const uint32_t lengths[]={4497,2101,2892,9750,9750,9750,9751,9750,9750,10501};
 for(int tr=2;tr<=11;tr++){track[tr].bytes=lengths[tr-2]*2352;track[tr].pcm=calloc(1,track[tr].bytes);assert(track[tr].pcm);for(int i=0;i<4;i++)synth(tr,i,12000+tr,-12000-tr);}
 synth(2,4496,12002,-12002);synth(4,2891,12004,-12004);
 startup_range_regression();
 MEM32(p+8)=516;assert(!command(0x803,0x3000));assert(MEM32(p+4)==CDID && status(6,0,0)==2);
 assert(status(3,0,0)==11);assert(status(0x4001,0x10,1)==1089);assert(status(0x4001,0x10,2)==1088);
 for(int tr=1;tr<=11;tr++)assert(status(2,0x10,tr)==msf(disc_start(tr)));
 assert(status(1,0,0)==msf(disc_end()-disc_start(1)));
 assert(status(2,0x400,0)==msf(disc_start(1)));
 /* MSF from/to is absolute disc time, not accidentally interpreted as TMSF. */
 assert(!range(msf(disc_start(2)),msf(disc_start(2)+2),12));assert(queued==4704);
 assert(((int16_t*)capture)[0]==12002 && ((int16_t*)capture)[1]==-12002);
 assert(command(0x808,0)==0);
 set_format(10);
 assert(!range(tmsf(2,4496*2352),tmsf(3,2352),13));assert(queued==152*2352);
 assert(((int16_t*)capture)[0]==12002);assert(((int16_t*)capture)[2352/2]==0);
 assert(((int16_t*)capture)[151*2352/2]==12003);
 queued-=151*2352;assert(status(8,0,0)==3 && status(2,0,0)==tmsf(3,0));
 queued=0;gp_music_poll();assert(message_n==1 && messages[0].reason==1 && messages[0].hwnd==123);
 gp_music_poll();assert(message_n==1);
 /* Uneven original gap: track4 audio +149 frames, not a hard-coded 150. */
 assert(!range(tmsf(4,2891*2352),tmsf(5,0),12));assert(queued==150*2352);
 assert(((int16_t*)capture)[0]==12004 && ((int16_t*)capture)[2352/2]==0);
 assert(!command(0x808,0));assert(status(2,0,0)==tmsf(4,0));
 /* Missing TO runs through the last track. */
 assert(!range(tmsf(10,0),0,4));assert(queued==MUSIC_QUEUE_BYTES);
 uint32_t whole=span(10)+span(11);consume(whole);
 assert(queued==0 && feed_track>last && status(8,0,0)==11);
 assert(!command(0x808,0));
 assert(!range(tmsf(2,0),tmsf(2,400*2352),13));
 unsigned before_refill=message_n;queued=0;gp_music_poll();
 assert(queued>0 && queued<=MUSIC_QUEUE_BYTES && message_n==before_refill);
 assert(!command(0x808,0));
 /* Pause and a live stereo-volume update preserve position and notification.
  * Rebuilding a paused queue must never transiently start the SDL device. */
 assert(!range(tmsf(2,0),tmsf(2,3*2352),13));queued-=2352;
 assert(!command(0x809,0));int before=unpauses;assert(status(4,0,0)==529);
 set_volume(0xffff0000u);assert(unpauses==before && queued==4704 && status(2,0,0)==tmsf(2,2352));
 assert(((int16_t*)capture)[0]==0 && ((int16_t*)capture)[1]==-12002);
 assert(!command(0x855,0));assert(status(4,0,0)==526);queued=0;gp_music_poll();assert(messages[message_n-1].reason==1);
 set_volume(0xffffffffu);
 assert(!range(tmsf(2,0),tmsf(2,2352),12));set_volume(0x80008000u);
 assert(((int16_t*)capture)[0]==(int16_t)(12002LL*32768/65535));
 assert(((int16_t*)capture)[1]==(int16_t)(-12002LL*32768/65535));
 {uint32_t a[]={0,p+20};assert(!hle_call_guest(hle_resolve("auxGetVolume"),2,a));assert(MEM32(p+20)==0x80008000u);}
 set_volume(0xffffffffu);
 /* Same endpoint replaces notification; changed endpoint aborts it. */
 assert(!range(tmsf(2,0),tmsf(2,3*2352),13));unsigned count=message_n;
 assert(!range(tmsf(2,2352),tmsf(2,3*2352),13));assert(message_n==count+1 && messages[count].reason==2);
 count=message_n;assert(!range(tmsf(2,0),tmsf(2,2*2352),13));assert(message_n==count+1 && messages[count].reason==4);
 count=message_n;assert(!command(0x808,0));assert(message_n==count+1 && messages[count].reason==4);
 assert(status(4,0,0)==525);assert(!command(0x809,0));assert(status(4,0,0)==525);
 assert(range(1,2,12)==282);assert(range(tmsf(2,3*2352),tmsf(2,2352),12)==282);
 assert(range(2|60u<<16,3,12)==282);
 assert(!command(0x804,0));MEM32(p+8)=516;assert(!command(0x803,0x3000));assert(status(6,0,0)==2 && status(2,0,0)==msf(disc_start(2)));
 toc_resume_regression();
 /* Real SDL dummy playback: exact nonzero stereo samples submitted, queue
  * drains, WAIT completes and exactly one completion event is produced. */
 real_audio=1;set_format(10);count=message_n;
 assert(!range(tmsf(2,0),tmsf(2,2*2352),15));assert(dev && !strcmp(SDL_GetCurrentAudioDriver(),"dummy"));
 assert(((int16_t*)capture)[0]==12002 && ((int16_t*)capture)[1]==-12002);
 assert(SDL_GetQueuedAudioSize(dev)==0 && message_n==count+1 && messages[count].reason==1);
 /* Real playback crosses the four-second refill boundary. A marker beyond
  * that boundary proves later PCM was supplied, with one completion notice. */
 synth(2,330,23456,-23456);count=message_n;
 assert(!range(tmsf(2,0),tmsf(2,375*2352),15));
 assert(SDL_GetQueuedAudioSize(dev)==0 && capture_n==375*2352);
 assert(((int16_t*)capture)[330*2352/2]==23456 && ((int16_t*)capture)[330*2352/2+1]==-23456);
 assert(message_n==count+1 && messages[count].reason==1);
 /* Real second guest caller can close or replace a blocking play. The waiter
  * must release the machine lock and never follow the replacement queue. */
 concurrent.parameter=hle_va(hle_alloc(32));
 for(int replacement=0;replacement<2;replacement++){
  if(replacement){MEM32(p+8)=516;assert(!command(0x803,0x3000));set_format(10);}
  concurrent.replace=replacement;
  MEM32(concurrent.parameter)=124;MEM32(concurrent.parameter+4)=tmsf(2,0);MEM32(concurrent.parameter+8)=tmsf(2,150*2352);
  pthread_t worker;assert(!pthread_create(&worker,NULL,interrupt_wait,NULL));
  count=message_n;uint32_t began=SDL_GetTicks();assert(!range(tmsf(2,0),tmsf(2,75*2352),15));uint32_t ended=SDL_GetTicks();
  assert(!pthread_join(worker,NULL));
  printf("MCI_WAIT %s: waiter=%u ms, other guest call=%u ms\n",replacement?"replacement":"close",ended-began,concurrent.finished-concurrent.started);
  assert(ended-began<700 && concurrent.finished-concurrent.started<700);
  assert(message_n==count+1 && messages[count].hwnd==123 && messages[count].reason==4);
  if(replacement){assert(opened && dev && paused && SDL_GetQueuedAudioSize(dev)>0 && notify==124);assert(!command(0x804,0));}
  else assert(!opened && !dev);
 }
 for(int i=2;i<=11;i++){free(track[i].pcm);track[i].pcm=NULL;}
 SDL_QuitSubSystem(SDL_INIT_AUDIO);
 puts("music: MSF/TMSF ranges, source gaps, positions/status, stereo volume, pause/resume, notifications, and real SDL dummy PCM drain passed");
}
