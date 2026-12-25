/* Optional real-clock check. Run with an external timeout, outside CTest.
 * Rows report microseconds. Delay the first sleep deliberately with "late". */
#include <SDL2/SDL_timer.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned pace_ms, sleeps, force_late;
static uint64_t pace_last, frequency;

static void measured_delay(unsigned ms){
    if(ms!=1 || ++sleeps>pace_ms || (force_late && sleeps>1)){
        fprintf(stderr,"unexpected sleep %u at pace %u\n",sleeps,pace_ms);
        exit(1);
    }
    SDL_Delay(force_late ? pace_ms+1 : ms);
}

#define SDL_Delay measured_delay
#include "../src/bench_pace.inc"
#undef SDL_Delay

static double us(uint64_t ticks){return 1e6*(double)ticks/(double)frequency;}

int main(int argc,char **argv){
    if(argc<3 || argc>4 || (argc==4 && strcmp(argv[3],"late")))return 2;
    char *end;
    long interval=strtol(argv[1],&end,10);
    if(*end || interval<1 || interval>1000)return 2;
    long calls=strtol(argv[2],&end,10);
    if(*end || calls<2 || calls>100000)return 2;
    pace_ms=(unsigned)interval;
    frequency=SDL_GetPerformanceFrequency();
    if(!frequency)return 1;
    const uint64_t span=frequency*pace_ms/1000u;
    unsigned overshoots=0;
    puts("call,elapsed_us,interval_us,late_us,sleeps,restarted");
    pace(1);
    uint64_t start=pace_last,previous=start;
    for(long i=1;i<calls;i++){
        const uint64_t target=pace_last+span;
        sleeps=0;
        force_late=argc==4 && !overshoots;
        pace(1);
        uint64_t now=SDL_GetPerformanceCounter();
        if(now<target || pace_last<target || pace_last>now)return 1;
        if(force_late && sleeps)overshoots++;
        printf("%ld,%.3f,%.3f,%.3f,%u,%d\n",i,us(now-start),us(now-previous),
               us(now-target),sleeps,pace_last!=target);
        previous=now;
    }
    return argc==4 && !overshoots;
}
