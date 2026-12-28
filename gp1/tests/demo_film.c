#include <sys/wait.h>
#include "demo_film.h"
#include <assert.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

#define SHA "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
#define HEADER "GPFILM 1 60 85 2 " SHA "\n"
#define ROW "4 10 20 30 1.2 -.1 0\n"
#define END "8 20 20 30 1.2 -.1 1 1 2 3\n"

static int parses(const char *s){
    FILE *f=tmpfile();assert(f);fputs(s,f);rewind(f);
    GPFilmTable t={0};
    int ok=gp_film_parse(f,&t);
    if(ok){
        assert(t.lens==85&&t.count==2&&t.rows[1].probe&&t.rows[1].focus[2]==3);
        free(t.rows);
    }
    fclose(f);
    return ok;
}
static int rgb(uint8_t *buf,size_t bytes){memset(buf,0,bytes);return 1;}
static void capture(int width,int height){
    unsetenv("GP_DEMO_FILM");
    assert(!gp_film_configure()&&!gp_film_requested()&&!gp_film_target());
    assert(!gp_film_present(NULL,0,0,0));
    assert(parses(HEADER ROW END));
    assert(!parses(HEADER ROW ROW));
    assert(!parses(HEADER END ROW));
    assert(!parses(HEADER ROW "8 nan 0 0 1 0 1\n"));
    assert(!parses(HEADER ROW "8 0 0 0 1 0 2\n"));
    assert(!parses(HEADER ROW END END));
    assert(!parses(HEADER ROW));
    assert(!parses("GPFILM 2 60 85 2 " SHA "\n" ROW END));
    assert(!parses(HEADER ROW "8 0 0 0 1 0 1 junk\n"));
    char file[]="/tmp/gpfilm.XXXXXX",log[64],out[64];
    int fd=mkstemp(file);assert(fd>=0);
    FILE *f=fdopen(fd,"w");assert(f);
    fputs(HEADER ROW END,f);fclose(f);
    int pipefd[2];assert(!pipe(pipefd));
    snprintf(out,sizeof out,"/proc/self/fd/%d",pipefd[1]);
    snprintf(log,sizeof log,"%s.csv",file);
    setenv("GP_DEMO_FILM",file,1);setenv("GP_DEMO_FILM_LOG",log,1);setenv("GP_DEMO_FILM_OUT",out,1);
    assert(gp_film_configure());unlink(file);
    pid_t child=fork();assert(child>=0);
    if(!child){
        close(pipefd[1]);char b[4096];size_t n=0;ssize_t r;
        while((r=read(pipefd[0],b,sizeof b))>0)n+=r;
        _exit(n!=(size_t)width*height*3);
    }
    FILE *demo=tmpfile();assert(demo);
    gp_film_start(demo,8);fclose(demo);
    int32_t craft[]={100,101,102};
    assert(gp_film_target()->ms==4&&!gp_film_view());
    gp_film_ready(4,0,craft);assert(gp_film_view()&&!gp_film_present(NULL,width,height,0));
    assert(gp_film_target()->ms==8&&!gp_film_view());
    close(pipefd[1]);close(pipefd[0]);
    gp_film_ready(8,0,craft);assert(gp_film_present(rgb,width,height,1));
    assert(!gp_film_target()&&!gp_film_view());unlink(log);
    int status;assert(waitpid(child,&status,0)==child&&status==0);
}
int main(void){
    pid_t pid=fork();assert(pid>=0);
    if(!pid){capture(3840,2160);exit(0);}
    int status;assert(waitpid(pid,&status,0)==pid&&status==0);
    capture(1920,1080);
    return 0;
}
