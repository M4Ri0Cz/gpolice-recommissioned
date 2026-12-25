/* Included by bench_input.c and the clock fixtures after the declarations
 * of frequency, pace_ms, pace_last and the two SDL timer functions. */
static void pace(int game){
    if(!pace_ms||!game)return;
    const uint64_t now=SDL_GetPerformanceCounter(),span=frequency*pace_ms/1000u;
    if(pace_last&&now-pace_last<span){
        const uint64_t until=pace_last+span;
        for(;;){
            const uint64_t current=SDL_GetPerformanceCounter();
            /* A sleep or preemption can cross the deadline. Check the same
             * sample we subtract, or the unsigned remainder can wrap. */
            if(current>=until)break;
            const uint64_t left=until-current;
            if(left*1000u/frequency<2u)break;
            SDL_Delay(1);
        }
        while(SDL_GetPerformanceCounter()<until){}
        pace_last=until;
    } else pace_last=now;
}
