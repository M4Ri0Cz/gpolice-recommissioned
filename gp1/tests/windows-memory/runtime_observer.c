/* Diagnostic executable only: no capture/input, guest writes or game hooks. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <SDL2/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "win32hle.h"
#include "render/native_render.h"

int gp_observer_game_main(int,wchar_t **);
void __real_SDL_GL_SwapWindow(SDL_Window *);
SDL_AudioDeviceID __real_SDL_OpenAudioDevice(const char *,int,const SDL_AudioSpec *,SDL_AudioSpec *,int);
static FILE *frames,*audio,*offsets;
static uint64_t origin,frequency,previous,last_offset;
static unsigned rows,device_count;
static int disk_mode,guest_ready;
static char directory[2048];
static struct {SDL_AudioDeviceID id;char path[2304];} devices[8];
typedef struct {unsigned valid,mission,continuation,demo,pause;} state;
static state observe_state(void){
 state s={0};if(!g_mem_base)return s;
 if(!guest_ready){
  const uint32_t addresses[]={0x509e60,0x50506f,0x532494};
  for(unsigned i=0;i<3;i++){MEMORY_BASIC_INFORMATION m;
   if(!VirtualQuery(hle_ptr(addresses[i]),&m,sizeof m)||m.State!=MEM_COMMIT||(m.Protect&(PAGE_NOACCESS|PAGE_GUARD)))return s;
  }guest_ready=1;
 }
 s.valid=1;s.mission=MEM8(0x509e88);s.continuation=MEM8(0x50506f);
 s.demo=MEM32(0x509e60);s.pause=MEM32(0x532494);return s;
}
static FILE *output(const char *name){char path[2304];int n=snprintf(path,sizeof path,"%s/%s",directory,name);return n>0&&(size_t)n<sizeof path?fopen(path,"wb"):NULL;}
static void close_outputs(void){if(frames)fclose(frames);if(audio)fclose(audio);if(offsets)fclose(offsets);frames=audio=offsets=NULL;}
void __wrap_SDL_GL_SwapWindow(SDL_Window *window){
 uint64_t begin=SDL_GetPerformanceCounter();state s=observe_state();gp_render_info info={0};gp_render_get_info(&info);
 __real_SDL_GL_SwapWindow(window);
 uint64_t end=SDL_GetPerformanceCounter();
 if(frames&&rows++<120000){
  fprintf(frames,"%.6f,%.6f,%.6f,%s,%u,%u,%u,%u,%u\n",(double)(end-origin)/frequency,previous?(double)(end-previous)*1000/frequency:0.0,(double)(end-begin)*1000/frequency,info.last_present_phase==GP_RENDER_GAME?"game":"frontend",s.valid,s.mission,s.continuation,s.demo,s.pause);
  if(end-last_offset>=frequency){fflush(frames);
   if(offsets){for(unsigned i=0;i<device_count;i++){WIN32_FILE_ATTRIBUTE_DATA f;if(GetFileAttributesExA(devices[i].path,GetFileExInfoStandard,&f))
    fprintf(offsets,"%.6f,%u,%llu,%u,%u,%u,%u,%u\n",(double)(end-origin)/frequency,devices[i].id,((unsigned long long)f.nFileSizeHigh<<32)|f.nFileSizeLow,s.valid,s.mission,s.continuation,s.demo,s.pause);
   }fflush(offsets);}
   last_offset=end;
  }
 }previous=end;
}
SDL_AudioDeviceID __wrap_SDL_OpenAudioDevice(const char *device,int capture,const SDL_AudioSpec *want,SDL_AudioSpec *got,int changes){
 char path[2304]={0};const char *selected=device;
 if(disk_mode&&!capture){
  if(device_count>=8){SDL_SetError("Observer audio device cap reached");return 0;}
  snprintf(path,sizeof path,"%s/audio-%02u.raw",directory,device_count+1);selected=path;
 }
 SDL_AudioSpec actual={0};SDL_AudioDeviceID id=__real_SDL_OpenAudioDevice(selected,capture,want,&actual,changes);
 if(id&&got)*got=actual;
 if(audio){state s=observe_state();fprintf(audio,"%.6f,%u,%d,%u,%u,%u,%s,%u,%u,%u,%u\n",(double)(SDL_GetPerformanceCounter()-origin)/frequency,id,id?actual.freq:0,id?actual.format:0,id?actual.channels:0,want&&want->callback?1:0,SDL_GetCurrentAudioDriver()?SDL_GetCurrentAudioDriver():"none",s.mission,s.continuation,s.demo,s.pause);fflush(audio);}
 if(id&&disk_mode&&!capture){devices[device_count].id=id;snprintf(devices[device_count].path,sizeof devices[device_count].path,"%s",path);device_count++;}
 return id;
}
static int audio_self_test(void){
 if(!disk_mode)return 64;
 if(SDL_InitSubSystem(SDL_INIT_AUDIO))return 2;
 SDL_AudioSpec spec={0};spec.freq=44100;spec.format=AUDIO_S16LSB;spec.channels=2;spec.samples=1024;
 SDL_AudioDeviceID a=SDL_OpenAudioDevice(NULL,0,&spec,NULL,0),b=SDL_OpenAudioDevice(NULL,0,&spec,NULL,0);
 if(!a||!b)return 2;
 int16_t data[4410*2];for(unsigned i=0;i<4410;i++){data[2*i]=(i/40)%2?8192:-8192;data[2*i+1]=-data[2*i];}
 if(SDL_QueueAudio(a,data,sizeof data)||SDL_QueueAudio(b,data,sizeof data))return 2;
 SDL_PauseAudioDevice(a,0);SDL_PauseAudioDevice(b,0);SDL_Delay(250);
 SDL_CloseAudioDevice(a);SDL_CloseAudioDevice(b);SDL_QuitSubSystem(SDL_INIT_AUDIO);
 puts("observer audio self-test: two separate stereo disk devices queued/drained without hardware");return 0;
}
int wmain(int argc,wchar_t **argv){
 const char *dir=getenv("GP_OBSERVE_DIR"),*mode=getenv("GP_OBSERVE_MODE");
 if(!dir||!mode||strlen(dir)>=sizeof directory){fprintf(stderr,"Observer requires private GP_OBSERVE_DIR and GP_OBSERVE_MODE=perf|audio\n");return 64;}
 disk_mode=!strcmp(mode,"audio");if(!disk_mode&&strcmp(mode,"perf"))return 64;
 if(disk_mode&&(!getenv("SDL_AUDIODRIVER")||strcmp(getenv("SDL_AUDIODRIVER"),"disk"))){fprintf(stderr,"Audio observation requires process-private disk driver\n");return 64;}
 snprintf(directory,sizeof directory,"%s",dir);origin=SDL_GetPerformanceCounter();frequency=SDL_GetPerformanceFrequency();
 frames=output("frames.csv");audio=output("audio-devices.csv");offsets=output("audio-offsets.csv");
 if(!frames||!audio||!offsets){close_outputs();return 2;}atexit(close_outputs);
 fprintf(frames,"seconds,interval_ms,swap_ms,phase,valid,mission,continuation,demo,pause\n");
 fprintf(audio,"seconds,device,rate,format,channels,callback,driver,mission,continuation,demo,pause\n");
 fprintf(offsets,"seconds,device,bytes,valid,mission,continuation,demo,pause\n");
 if(argc==2&&!wcscmp(argv[1],L"--observer-audio-self-test"))return audio_self_test();
 return gp_observer_game_main(argc,argv);
}
