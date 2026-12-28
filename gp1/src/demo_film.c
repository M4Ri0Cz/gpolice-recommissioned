/* One replay cursor, one pending world draw, one write per emitted row. */
#include "demo_film.h"
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

static GPFilmTable film;
static unsigned row;
static uint64_t reached_ms;
static int started, ready;
static int32_t player[3];
static FILE *logfile, *pipe_out;
static uint8_t *pixels;
static size_t frame_bytes;

_Noreturn void gp_film_fail(const char *why){
    fprintf(stderr,"[film] row %u: %s\n",row,why);
    fflush(stderr);
    _Exit(2);
}
static int line(FILE *in,char s[512]){
    return fgets(s,512,in) && (strchr(s,'\n') || feof(in));
}
int gp_film_parse(FILE *in, GPFilmTable *out){
    GPFilmTable t={0};
    char s[512],extra;
    if(!line(in,s) || sscanf(s,"GPFILM 1 %u %u %u %64[0-9a-f] %c",
           &t.fps,&t.lens,&t.count,t.digest,&extra)!=4 || strlen(t.digest)!=64 ||
       !t.fps || t.fps>240 || t.lens<10 || t.lens>250 || !t.count || t.count>1000000)return 0;
    t.rows=calloc(t.count,sizeof *t.rows);
    if(!t.rows)return 0;
    unsigned emitted=0;
    for(unsigned i=0;i<t.count;i++){
        GPFilmRow *r=&t.rows[i];
        GPCameraPose *p=&r->pose;
        int n=0;
        if(!line(in,s)||sscanf(s,"%"SCNu64" %lf %lf %lf %lf %lf %d %n",&r->ms,
            p->position,p->position+1,p->position+2,&p->yaw,&p->pitch,&r->emit,&n)!=7||
            r->ms>UINT32_MAX || (i&&r->ms<=t.rows[i-1].ms) || (r->emit!=0&&r->emit!=1) ||
            !(fabs(p->yaw)<=6.284 && fabs(p->pitch)<1.571))goto bad;
        if(s[n]){
            if(sscanf(s+n,"%lf %lf %lf %c",r->focus,r->focus+1,r->focus+2,&extra)!=3)goto bad;
            r->probe=1;
        }
        for(int j=0;j<3;j++)if(!(fabs(p->position[j])<=16777216 && fabs(r->focus[j])<=16777216))goto bad;
        emitted+=r->emit;
    }
    if(!emitted || fgetc(in)!=EOF || ferror(in))goto bad;
    *out=t;
    return 1;
bad:
    free(t.rows);
    return 0;
}
#ifndef _WIN32
static void complete(void){
    if(row!=film.count)gp_film_fail("playback ended before the final row");
}
#endif
int gp_film_configure(void){
    const char *path=getenv("GP_DEMO_FILM");
    if(!path||!*path)return 0;
#ifdef _WIN32
    gp_film_fail("offline film capture requires the Linux pipe and helper");
#else
    FILE *in=fopen(path,"r");
    if(!in || !gp_film_parse(in,&film))gp_film_fail("unreadable or invalid camera table");
    fclose(in);
    signal(SIGPIPE,SIG_IGN);
    atexit(complete);
    return 1;
#endif
}
int gp_film_requested(void){return film.count!=0;}
/* Read the very same open file as the player. No shell or path arguments. */
#ifndef _WIN32
static int matches(FILE *demo){
    extern char **environ;
    int fd[2],status;
    pid_t pid;
    char *args[]={"sha256sum",NULL},sum[65]={0};
    posix_spawn_file_actions_t actions;
    off_t saved=ftello(demo);
    if(saved<0 || fflush(demo) || lseek(fileno(demo),0,SEEK_SET)<0 ||
       pipe(fd) || posix_spawn_file_actions_init(&actions) ||
       posix_spawn_file_actions_adddup2(&actions,fileno(demo),STDIN_FILENO) ||
       posix_spawn_file_actions_adddup2(&actions,fd[1],STDOUT_FILENO) ||
       posix_spawn_file_actions_addclose(&actions,fd[0]) ||
       posix_spawn(&pid,"/usr/bin/sha256sum",&actions,NULL,args,environ))return 0;
    posix_spawn_file_actions_destroy(&actions);
    close(fd[1]);
    ssize_t got=read(fd[0],sum,64);
    close(fd[0]);
    while(waitpid(pid,&status,0)<0)if(errno!=EINTR)return 0;
    return got==64 && status==0 && !strcmp(film.digest,sum) && !fseeko(demo,saved,SEEK_SET);
}
#endif
void gp_film_start(FILE *demo,uint64_t duration){
#ifdef _WIN32
    (void)demo;
    (void)duration;
    if(gp_film_requested())gp_film_fail("offline film capture requires Linux");
#else
    if(!gp_film_requested())return;
    if(started||film.rows[film.count-1].ms>duration)gp_film_fail("table exceeds clip or playback restarted");
    if(!matches(demo))gp_film_fail("recording SHA-256 mismatch or sha256sum unavailable");
    const char *path=getenv("GP_DEMO_FILM_OUT"),*log=getenv("GP_DEMO_FILM_LOG");
    struct stat st;
    if(!path||stat(path,&st)||!S_ISFIFO(st.st_mode))gp_film_fail("GP_DEMO_FILM_OUT must name a pipe");
    if(!log||!(logfile=fopen(log,"wx")))gp_film_fail("need a new GP_DEMO_FILM_LOG");
    pipe_out=fopen(path,"wb");
    if(!pipe_out)gp_film_fail("cannot open frame pipe");
    fputs("row,asked,reached,x,y,z,yaw,pitch,lens,emit,visible,differences,px,py,pz\n",logfile);
    started=1;
#endif
}
const GPFilmRow *gp_film_target(void){return started && row<film.count?film.rows+row:NULL;}
const GPFilmRow *gp_film_view(void){return ready?gp_film_target():NULL;}
unsigned gp_film_lens(void){return film.lens;}
void gp_film_ready(uint64_t reached,unsigned differences,const int32_t craft[3]){
    const GPFilmRow *r=gp_film_target();
    if(!r)return;
    if(differences)gp_film_fail("replay differs");
    if(ready||reached!=r->ms)gp_film_fail("row missed the recorded clock");
    reached_ms=reached;
    memcpy(player,craft,sizeof player);
    ready=1;
}
int gp_film_present(int (*read_rgb)(uint8_t *,size_t),int width,int height,int visible){
    const GPFilmRow *r=gp_film_view();
    if(!r)return 0;
    if(!((width==1920 && height==1080)||(width==3840 && height==2160)))
        gp_film_fail("expected 1920 x 1080 or 3840 x 2160");
    const size_t bytes=(size_t)width*height*3;
    if(!pixels){
        pixels=malloc(bytes);
        if(!pixels)gp_film_fail("cannot allocate RGB buffer");
        frame_bytes=bytes;
        fprintf(stderr,"[film] RGB24 %d x %d\n",width,height);
    }
    if(bytes!=frame_bytes)gp_film_fail("drawable changed during capture");
    if(r->emit && (!read_rgb(pixels,bytes)||fwrite(pixels,1,bytes,pipe_out)!=bytes||fflush(pipe_out)))
        gp_film_fail("readback failed or encoder closed the pipe");
    const double *p=r->pose.position;
    if(fprintf(logfile,"%u,%"PRIu64",%"PRIu64",%.0f,%.0f,%.0f,%.10g,%.10g,%u,%d,%d,0,%d,%d,%d\n",
        row,r->ms,reached_ms,p[0],p[1],p[2],r->pose.yaw,r->pose.pitch,film.lens,r->emit,visible,
        player[0],player[1],player[2])<0||fflush(logfile))gp_film_fail("log write failed");
    ready=0;
    if(++row<film.count)return 0;
    if(fclose(pipe_out)||fclose(logfile))gp_film_fail("output close failed");
    free(pixels);free(film.rows);
    fprintf(stderr,"[film] complete: %u rows\n",row);
    return 1;
}
