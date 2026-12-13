#include "projection_range.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;} } while(0)
static int32_t wrap(int64_t v){return (int32_t)(uint32_t)(uint64_t)v;}
static int projected(int x,int focal,int64_t translation,int depth,unsigned shift){
    int64_t n=((int64_t)x*focal>>shift)+(translation>>shift)*focal;
    return (int)(n/(depth>>shift))>>1;
}
int main(void){
    CHECK(gp_light_projection_limit(319u<<16)==6500000u);
    CHECK(gp_light_projection_limit(0)==6500000u);
    CHECK(gp_light_projection_limit(1919u<<16)==1086295u);
    CHECK(gp_light_projection_limit((uint32_t)(uint16_t)-1919<<16)==1086295u);
    /* Mission 9 capture: the object translation multiplication wraps first,
     * then the negative local corner crosses back into the positive domain.
     * One physical light becomes a 956-pixel-wide one-pixel-high quad. */
    int focal=1919,translation=1119671,depth=2242926;
    int32_t old_offset=wrap((int64_t)translation*focal);
    CHECK(old_offset==-2146318647);
    CHECK((wrap((int64_t)-1869*focal+old_offset)/depth>>1)==478);
    CHECK((wrap((int64_t)1868*focal+old_offset)/depth>>1)==-478);
    unsigned shift=0;int t=translation;
    while(abs(t)>(int)gp_light_projection_limit((uint32_t)focal<<16)){t>>=1;shift++;}
    CHECK(shift==1);
    CHECK(abs(projected(-1869,focal,translation,depth,shift)-projected(1868,focal,translation,depth,shift))<=1);
    /* Follow-up real frame 12707: the 487988 product itself still fits.
     * Adding the first local corner at 4892F4 is the first overflow; the
     * other three corners stay near x=-1655, creating a false long face. */
    CHECK((int64_t)-557919*3839==-2141851041LL);
    CHECK((wrap((int64_t)-2077*3839-2141851041LL)/645856>>1)==1660);
    CHECK(projected(-2077,3839,-557919,645856,1)==-1664);
    CHECK(abs(-557919)>(int)gp_light_projection_limit(3839u<<16));
    /* The same overflow contract governs vertical projection. Exercise every
     * signed-16 coefficient including INT16_MIN, both translation signs and
     * the two extreme local corners after the OEM range-reduction loop. */
    unsigned long checks=0;
    for(int f=-32768;f<=32767;f++){
        uint32_t limit=gp_light_projection_limit((uint32_t)(uint16_t)f<<16);
        CHECK(limit>0&&limit<=6500000u);
        for(int sign=-1;sign<=1;sign+=2)for(int c=-32768;c<=32767;c+=65535){
            int64_t n=(int64_t)sign*limit*f+(int64_t)c*f;
            CHECK(n>=INT32_MIN&&n<=INT32_MAX);checks++;
        }
    }
    printf("Projection range passed: captured horizontal/vertical contract, %lu boundary cases\n",checks);
    return 0;
}
