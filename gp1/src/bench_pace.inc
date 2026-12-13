/* Shared with the deterministic clock test; included after the pacer state. */
static void pace(int game){
    if(!pace_ms||!game)return;
    const uint64_t now=SDL_GetPerformanceCounter(),span=frequency*pace_ms/1000u;
    if(pace_last&&now-pace_last<span){
        const uint64_t until=pace_last+span;
        for(;;){
            const uint64_t current=SDL_GetPerformanceCounter();
            /* A sleep may wake at or after the deadline. Compare before
             * unsigned subtraction so an overshoot cannot wrap to a long wait. */
            if(current>=until)break;
            const uint64_t left=until-current;
            if(left*1000u/frequency<2u)break;
            SDL_Delay(1);
        }
        while(SDL_GetPerformanceCounter()<until){}
        pace_last=until;
    } else pace_last=now;
}
