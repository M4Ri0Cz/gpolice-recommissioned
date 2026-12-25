#include "../../shared/crt_presentation.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void){
    const int rates[]={24,30,50,60,75,90,120,144,165,240};
    const int sizes[][2]={{640,480},{800,600},{1280,720},{1920,1080},{1920,1200},
        {2560,1440},{3200,2000},{3440,1440},{3840,2160},{5120,1440},{1080,1080},{1200,1600},{1080,1920}};
    unsigned checks=0;
    for(unsigned r=0;r<sizeof rates/sizeof *rates;r++){
        gp_crt_state s={0};gp_crt_select(&s,GP_CRT_MOVIE,0);
        assert(gp_crt_position(&s,0)==1);gp_crt_select(&s,GP_CRT_MENU,1);
        float previous=1;
        for(int frame=0;frame<=rates[r];frame++){
            double time=1+(double)frame/rates[r];float value=gp_crt_position(&s,time);
            assert(value>=0&&value<=previous);previous=value;checks++;
        }
        assert(gp_crt_position(&s,2)==0);assert(!gp_crt_animating(&s,2));
        gp_crt_select(&s,GP_CRT_MOVIE,3);assert(gp_crt_position(&s,3)==0);
        assert(fabsf(gp_crt_position(&s,3.5)-.5f)<.00001);
        gp_crt_select(&s,GP_CRT_LOADING,3.5);assert(s.to==1);
        assert(fabsf(gp_crt_position(&s,3.5)-.5f)<.00001);
        assert(gp_crt_position(&s,4.5)==1);
        gp_crt_select(&s,GP_CRT_LOADING,5);assert(gp_crt_position(&s,5)==1);
        gp_crt_select(&s,GP_CRT_GAME,6);assert(!gp_crt_animating(&s,6));
        gp_crt_select(&s,GP_CRT_MENU,7);assert(gp_crt_position(&s,7)==0);
        gp_crt_select(&s,GP_CRT_LOADING,8);assert(s.to==GP_CRT_DETAIL_ZOOM);
        gp_crt_select(&s,GP_CRT_MENU,8);gp_crt_select(&s,GP_CRT_DETAIL,9);
        for(int frame=0;frame<=rates[r];frame++){
            double time=9+(double)frame/rates[r];
            assert(gp_crt_environment(&s,time)==1);checks++;
        }
        assert(gp_crt_position(&s,10)==GP_CRT_DETAIL_ZOOM);
        gp_crt_select(&s,GP_CRT_MOVIE,10);
        float opacity=gp_crt_environment(&s,10.3),camera=gp_crt_position(&s,10.3);
        gp_crt_select(&s,GP_CRT_DETAIL,10.3);
        assert(gp_crt_environment(&s,10.3)==opacity&&gp_crt_position(&s,10.3)==camera);
        assert(gp_crt_environment(&s,11.3)==1&&gp_crt_position(&s,11.3)==GP_CRT_DETAIL_ZOOM);
        gp_crt_select(&s,GP_CRT_MENU,12);assert(gp_crt_position(&s,13)==0);
        // Rapid cancellation preserves continuity instead of jumping cameras.
        gp_crt_select(&s,GP_CRT_MOVIE,14);float before=gp_crt_position(&s,14.2);
        gp_crt_select(&s,GP_CRT_MENU,14.2);assert(fabsf(gp_crt_position(&s,14.2)-before)<.00001);
    }
    for(unsigned n=0;n<sizeof sizes/sizeof *sizes;n++)for(int step=0;step<=100;step++){
        int w=sizes[n][0],h=sizes[n][1];float z=step/100.f;
        gp_crt_view v=gp_crt_geometry(w,h,z);
        assert(fabsf(v.width/v.height-4.f/3)<.00001);
        assert(v.environment>=0&&v.environment<=1);
        int x,y;assert(gp_crt_map_point(&v,v.x+v.width/2,v.y+v.height/2,640,480,&x,&y));
        assert(abs(x-320)<=1&&abs(y-240)<=1);
        assert(!gp_crt_map_point(&v,v.x-1,v.y+v.height/2,640,480,&x,&y)&&x==-1&&y==-1);
        if(step==100){assert(fabsf(v.x-(w-v.width)/2)<.001);assert(fabsf(v.y-(h-v.height)/2)<.001);}
        if(!step){assert(fabsf(v.scale-h/1191.f)<.00001);assert(fabsf(v.scene_y)<.00001);}
        if(step==75){
            assert(fabsf(v.height-h*816.f/888.f)<.001);
            assert(fabsf(v.scale-h/888.f)<.00001);
            if((float)w/h<1088.f/888.f)assert(v.x<0&&v.x+v.width>w);
            assert(fabsf(v.x-(w-v.width)/2)<.001&&fabsf(v.y-(h-v.height)/2)<.001);
        }
        // Warp forward from a known source point, then use the real inverse
        // mapping, including corners near menu controls and noninteger scales.
        for(int iy=1;iy<10;iy++)for(int ix=1;ix<10;ix++){
            float tx=ix*.1f*2-1,ty=iy*.1f*2-1,px=tx,py=ty;
            for(int i=0;i<16;i++){px=tx/(1.018f*(1+.018f*py*py));py=ty/(1.018f*(1+.018f*px*px));}
            assert(gp_crt_map_point(&v,v.x+(px+1)*.5f*v.width,v.y+(py+1)*.5f*v.height,640,480,&x,&y));
            assert(abs(x-(int)(ix*.1f*640))<=1&&abs(y-(int)(iy*.1f*480))<=1);checks++;
        }
    }
    printf("PASS %u CRT timing, aspect, crop and curved-pointer checks\n",checks);
}
