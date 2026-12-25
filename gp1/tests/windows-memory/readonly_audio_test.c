#include "../../../shared/readonly_file.h"
#include <assert.h>
#include <stdio.h>
int wmain(int argc,wchar_t **wide){
 assert(argc==4);char bytes[4][32768];char *argv[4];
 for(int i=0;i<4;i++){assert(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide[i],-1,bytes[i],sizeof bytes[i],NULL,NULL)>0);argv[i]=bytes[i];}
 gp_readonly_file f={0};
 DWORD before=0,after=0;assert(GetProcessHandleCount(GetCurrentProcess(),&before));
 FILE *stream=gp_readonly_stream(argv[1]);assert(stream);char sample[6];assert(fread(sample,1,6,stream)==6&&!memcmp(sample,"GPTEST",6));assert(!fclose(stream));
 assert(gp_readonly_open(&f,argv[1]));assert(f.size==6&&memcmp(f.data,"GPTEST",6)==0);
 MEMORY_BASIC_INFORMATION info;assert(VirtualQuery(f.data,&info,sizeof info)==sizeof info);
 assert(info.Type==MEM_MAPPED&&info.Protect==PAGE_READONLY);
 const void *original=f.data;
 assert(!gp_readonly_open(&f,argv[2]));assert(f.data==original&&f.size==6);
 assert(!gp_readonly_open(&f,argv[3]));assert(f.data==original);
 assert(!gp_readonly_open(&f,"\xff"));assert(f.data==original);
 gp_readonly_close(&f);assert(!f.data&&!f.size);gp_readonly_close(&f);
 for(unsigned i=0;i<32;i++){assert(gp_readonly_open(&f,argv[1]));gp_readonly_close(&f);}
 assert(GetProcessHandleCount(GetCurrentProcess(),&after));assert(after<=before);
 puts("PASS: Unicode, read-only mapping, failed-open preservation, close and handle lifetime");return 0;
}
