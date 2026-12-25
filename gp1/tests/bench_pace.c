/* Each number is a counter read. At D the clock stays put until the
 * required SDL_Delay(1). This lets both the original loop and the fix
 * reach the same late wake. All repeated reads are bounded. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define D UINT64_MAX
static const char *scenario;
static const uint64_t *script;
static unsigned count, position, reads, pace_ms;
static uint64_t frequency, pace_last;

#define CHECK(x) do { if(!(x)){ \
    fprintf(stderr,"%s, event %u, line %d: %s\n",scenario,position,__LINE__,#x); \
    exit(1); \
} } while(0)

static uint64_t SDL_GetPerformanceCounter(void){
    CHECK(count && ++reads<=32);
    if(position && position<count && script[position]==D)return script[position-1];
    unsigned i=position<count ? position++ : count-1;
    CHECK(script[i]!=D);
    return script[i];
}

static void SDL_Delay(unsigned ms){
    CHECK(ms==1);
    CHECK(position<count && script[position]==D);
    ++position;
}

#include "../src/bench_pace.inc"

static unsigned passed;
static void run(const char *name,int game,unsigned interval,uint64_t hz,
                uint64_t previous,uint64_t target,const uint64_t *events,unsigned n){
    scenario=name;
    script=events;
    count=n;
    position=reads=0;
    pace_ms=interval;
    frequency=hz;
    pace_last=previous;
    pace(game);
    CHECK(position==count);
    if(count<=1)CHECK(reads==count);
    CHECK(pace_last==target);
    ++passed;
}

#define FLIGHT(name,interval,hz,previous,target,...) do { \
    const uint64_t events[]={__VA_ARGS__}; \
    run(name,1,interval,hz,previous,target,events,sizeof events/sizeof events[0]); \
} while(0)

int main(void){
    FLIGHT("oversleep",14,1000,1000,1014,1001,D,1015);
    FLIGHT("recover nominal schedule",14,1000,pace_last,1028,1026,1027,1028);
    FLIGHT("preempted to deadline",14,1000,1000,1014,1001,1014);
    FLIGHT("preempted past deadline",14,1000,1000,1014,1001,1017);
    FLIGHT("short spin",14,1000,1000,1014,1012,1013,1013,1013,1014);
    FLIGHT("initial",14,1000,0,2000,2000);
    FLIGHT("late entry",14,1000,1000,1020,1020);
    FLIGHT("exact entry",14,1000,1000,1014,1014);
    run("disabled",1,0,1000,123,123,NULL,0);
    run("outside gameplay",0,14,1000,123,123,NULL,0);

    FLIGHT("multiple sleeps",14,1000,1000,1014,1009,1009,D,1010,D,1011,D,1012,D,1013,1014);
    FLIGHT("exact wake",14,1000,1000,1014,1001,1001,D,1014);
    FLIGHT("long interruption",14,1000,1000,1014,1001,1001,D,9000);
    FLIGHT("restart after interruption",14,1000,pace_last,9010,9010);
    FLIGHT("exactly 2 ms",14,1000000,1000000,1014000,1011999,1012000,D,1014000);
    FLIGHT("one tick below 2 ms",14,1000000,1000000,1014000,1012000,1012001,1013999,1014000);
    FLIGHT("nanosecond overshoot",14,1000000000,5000000000,5014000000,
           5001000000,5002000000,D,5014000001);
    FLIGHT("fractional ticks per ms",7,32768,1000,1229,1100,1163,D,1199,1228,1229);
    FLIGHT("minimum",1,1000000,1000,2000,1001,1002,1999,2000);
    FLIGHT("maximum",1000,1000000000,1000000000,2000000000,
           1000000001,1000000002,D,1999000000,2000000000);
    printf("Pacer passed: %u scripted cases\n",passed);
    return 0;
}
