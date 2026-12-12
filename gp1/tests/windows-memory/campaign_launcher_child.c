/* Synthetic child for the real portable bootstrap; never starts the game. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
int wmain(int argc,wchar_t **argv){
    if(argc!=5||GetEnvironmentVariableW(L"GP_HEADLESS",NULL,0)||GetEnvironmentVariableW(L"SDL_AUDIODRIVER",NULL,0))return 17;
    wchar_t file[4096];swprintf(file,4096,L"%ls\\child.marker",argv[3]);FILE *f=_wfopen(file,L"wb");if(!f)return 18;
    fputs("private child entered",f);fclose(f);
    char bytes[8192];memset(bytes,'x',sizeof bytes);
    for(unsigned i=0;i<768;i++)fwrite(bytes,1,sizeof bytes,stderr);
    fputs("\nfixture-end\n",stderr);return 0;
}
