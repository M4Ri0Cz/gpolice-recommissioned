/* Real config-store write/read in host UTF-8 paths, also used by runtime smoke. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "host_path_io.h"
#include "windows_startup.h"
#include "config_store.h"
static int exercise(const char *mode,const char *path) {
    GPConfig before,out;char error[512]={0};gp_config_defaults(&before);
    if(gp_config_read(&before,path,error,sizeof error)){fprintf(stderr,"%s\n",error);return 1;}
    if(!strcmp(mode,"--write")){
        const GPConfigChange changes[]={{"Graphics","AntiAliasing","off"},{"Keyboard","Fire","KEY_G"}};
        if(gp_config_store(path,&before,changes,2,&out,error,sizeof error)){fprintf(stderr,"%s\n",error);return 1;}
    }else if(strcmp(mode,"--read"))return 2;
    gp_config_defaults(&out);
    if(gp_config_read(&out,path,error,sizeof error)||strcmp(gp_config_string(&out,"Graphics","AntiAliasing"),"off")||
       strcmp(gp_config_string(&out,"Keyboard","Fire"),"KEY_G"))return 1;
    puts("Unicode config-store: AntiAliasing=off, Fire=KEY_G preserved");return 0;
}
int wmain(int argc,wchar_t **argv) {
    char **args=gp_windows_utf8_arguments(argc,argv);if(!args)return 2;
    int result=2;
    if(argc==3)result=exercise(args[1],args[2]);
    else if(argc==1){
        wchar_t temp[32768],root[32768],file[32768],lock[32768];
        DWORD n=GetTempPathW(32768,temp);if(!n||n>=32768)abort();
        if(!GetTempFileNameW(temp,L"gpu",0,root)||!DeleteFileW(root)||!CreateDirectoryW(root,NULL))abort();
        swprintf(file,32768,L"%ls\\nastavení-Žluťoučký-音.ini",root);
        wchar_t *path_args[]={L"probe",file};char **u=gp_windows_utf8_arguments(2,path_args);if(!u)abort();
        FILE *f=gp_host_fopen(u[1],"wb");if(!f)abort();
        fputs("; keep comment\n[Native]\nConfigVersion=2\n[Graphics]\nAntiAliasing=smaa\n[Keyboard]\nFire=KEY_F\n",f);if(fclose(f))abort();
        result=exercise("--write",u[1])||exercise("--read",u[1]);
        gp_windows_free_arguments(2,u);swprintf(lock,32768,L"%ls.lock",file);
        if(!DeleteFileW(file))abort();
        if(GetFileAttributesW(lock)!=INVALID_FILE_ATTRIBUTES&&!DeleteFileW(lock))abort();
        if(!RemoveDirectoryW(root))abort();
    }
    gp_windows_free_arguments(argc,args);return result;
}
