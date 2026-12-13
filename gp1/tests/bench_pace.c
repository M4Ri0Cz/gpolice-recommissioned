#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned pace_ms;
static uint64_t pace_last,frequency=1000;
static uint64_t times[8],wake;
static unsigned count,index_,delays;
static uint64_t SDL_GetPerformanceCounter(void){
    CHECK(index_<16);unsigned i=index_++;return times[i<count?i:count-1];
}
static void SDL_Delay(unsigned ms){
    CHECK(ms==1);CHECK(++delays<=1);
    for(unsigned i=index_;i<8;i++)times[i]=wake;
    count=8;
}
#include "../src/bench_pace.inc"
static void reset(unsigned enabled,uint64_t last,uint64_t a,uint64_t b,uint64_t c){
    pace_ms=enabled;pace_last=last;times[0]=a;times[1]=b;times[2]=c;
    count=3;index_=delays=0;wake=1015;
}
int main(void){
    /* Before deadline, a 1 ms sleep overshoots it. It must not sleep again. */
    reset(14,1000,1001,1001,1001);pace(1);CHECK(delays==1&&pace_last==1014);
    reset(14,1000,1001,1014,1014);pace(1);CHECK(delays==0&&pace_last==1014);
    reset(14,1000,1001,1017,1017);pace(1);CHECK(delays==0&&pace_last==1014);
    /* Retain the final sub-2-ms spin and the existing next-frame deadline. */
    reset(14,1000,1012,1013,1014);pace(1);CHECK(delays==0&&pace_last==1014);
    reset(14,0,2000,2000,2000);pace(1);CHECK(delays==0&&pace_last==2000&&index_==1);
    reset(14,1000,1020,1020,1020);pace(1);CHECK(delays==0&&pace_last==1020&&index_==1);
    reset(14,1000,1014,1014,1014);pace(1);CHECK(delays==0&&pace_last==1014&&index_==1);
    /* PACE off (also the ordinary STEP-off/PACE-off path) never reads a clock. */
    reset(0,123,9999,9999,9999);pace(1);CHECK(index_==0&&delays==0&&pace_last==123);
    reset(14,123,9999,9999,9999);pace(0);CHECK(index_==0&&delays==0&&pace_last==123);
    puts("Pacer passed: 9 deadline/oversleep/disabled cases using production pace()");return 0;
}
