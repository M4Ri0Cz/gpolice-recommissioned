#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "config_store.h"

void gp_config_store_test_fail(unsigned point);
static wchar_t root_w[MAX_PATH],dir_w[MAX_PATH],file_w[MAX_PATH],alias_w[MAX_PATH],junction_w[MAX_PATH];
static char root[1024],dir[1100],file[1200],alias[1200];
static char original[1<<20],current[1<<20];
static void require(int ok,const char *what){if(!ok){fprintf(stderr,"FAIL: %s (winerr=%lu errno=%d)\n",what,GetLastError(),errno);exit(1);}}
static void convert(const wchar_t *w,char *out,int cap){require(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,w,-1,out,cap,NULL,NULL)>0,"UTF-8 path");}
static void read_bytes(const wchar_t *path,char *out,size_t capacity,DWORD *size){HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);require(h!=INVALID_HANDLE_VALUE,"open config for evidence");DWORD got=0;require(ReadFile(h,out,(DWORD)capacity,&got,NULL)!=0,"read config evidence");CloseHandle(h);*size=got;}
static void copy_template_to(const wchar_t *target){wchar_t template_path[MAX_PATH];require(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,GP_CONFIG_TEMPLATE_PATH,-1,template_path,MAX_PATH)>0,"template path conversion");HANDLE in=CreateFileW(template_path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);require(in!=INVALID_HANDLE_VALUE,"open tracked config template");HANDLE out=CreateFileW(target,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);require(out!=INVALID_HANDLE_VALUE,"create private config fixture");char buf[16384];DWORD n;while(ReadFile(in,buf,sizeof buf,&n,NULL)&&n){DWORD wrote=0;require(WriteFile(out,buf,n,&wrote,NULL)&&wrote==n,"copy private config fixture");}CloseHandle(in);CloseHandle(out);}
static int update(const GPConfig *expected,const char *value,GPConfig *out,char *error){GPConfigChange change={"Mouse","SensitivityX",value};return gp_config_store(file,expected,&change,1,out,error,512);}
/* The persistent .lock is intentional; every candidate must disappear. */
static void require_no_candidates(const wchar_t *directory) {
    wchar_t pattern[MAX_PATH];_snwprintf(pattern,MAX_PATH,L"%s\\*",directory);pattern[MAX_PATH-1]=0;
    WIN32_FIND_DATAW data;HANDLE find=FindFirstFileW(pattern,&data);
    require(find!=INVALID_HANDLE_VALUE,"enumerate Modify fixture");
    unsigned files=0;
    do {
        if(!wcscmp(data.cFileName,L".")||!wcscmp(data.cFileName,L".."))continue;
        require(!(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY),"no unexpected Modify fixture subdirectory");
        require(!wcscmp(data.cFileName,L"GPoliceNative.ini")||!wcscmp(data.cFileName,L"GPoliceNative.ini.lock"),"no temporary INI candidate remains under Modify");
        ++files;
    } while(FindNextFileW(find,&data));
    DWORD error=GetLastError();FindClose(find);
    require(error==ERROR_NO_MORE_FILES&&files==2,"only INI and persistent lock remain under Modify");
}
static void modify_access_scenario(PSID user_sid) {
    wchar_t directory[MAX_PATH],ini[MAX_PATH],lock_path[MAX_PATH],sddl[256];char path[1200],error[512];
    _snwprintf(directory,MAX_PATH,L"%s\\modify",root_w);directory[MAX_PATH-1]=0;
    _snwprintf(ini,MAX_PATH,L"%s\\GPoliceNative.ini",directory);ini[MAX_PATH-1]=0;
    _snwprintf(lock_path,MAX_PATH,L"%s.lock",ini);lock_path[MAX_PATH-1]=0;
    const DWORD rights=FILE_GENERIC_READ|FILE_GENERIC_WRITE|FILE_GENERIC_EXECUTE|DELETE|SYNCHRONIZE;
    require(!(rights&FILE_DELETE_CHILD),"Modify mask excludes FILE_DELETE_CHILD");
    LPWSTR sid_text=NULL;require(ConvertSidToStringSidW(user_sid,&sid_text)!=0,"Modify fixture SID text");
    _snwprintf(sddl,256,L"D:P(A;OICI;0x%08lx;;;%s)",rights,sid_text);sddl[255]=0;LocalFree(sid_text);
    PSECURITY_DESCRIPTOR descriptor=NULL;
    require(ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl,SDDL_REVISION_1,&descriptor,NULL)!=0,"protected Modify descriptor");
    SECURITY_ATTRIBUTES attributes={sizeof attributes,descriptor,FALSE};
    require(CreateDirectoryW(directory,&attributes)!=0,"create private protected Modify directory");LocalFree(descriptor);

    PACL acl=NULL;PSECURITY_DESCRIPTOR actual=NULL;SECURITY_DESCRIPTOR_CONTROL control;DWORD revision;
    require(GetNamedSecurityInfoW(directory,SE_FILE_OBJECT,DACL_SECURITY_INFORMATION,NULL,NULL,&acl,NULL,&actual)==ERROR_SUCCESS,"read actual Modify ACL");
    require(GetSecurityDescriptorControl(actual,&control,&revision)&&(control&SE_DACL_PROTECTED),"Modify DACL is protected from inheritance");
    require(acl&&acl->AceCount==1,"Modify directory has exactly one allow ACE");
    ACCESS_ALLOWED_ACE *ace=NULL;require(GetAce(acl,0,(void **)&ace)!=0,"read Modify allow ACE");
    require(ace->Header.AceType==ACCESS_ALLOWED_ACE_TYPE&&ace->Mask==rights&&EqualSid(&ace->SidStart,user_sid),"actual ACL grants current user Modify plus Synchronize only");
    require(!(ace->Header.AceFlags&INHERITED_ACE)&&(ace->Header.AceFlags&(OBJECT_INHERIT_ACE|CONTAINER_INHERIT_ACE))==(OBJECT_INHERIT_ACE|CONTAINER_INHERIT_ACE),"Modify ACE is explicit and inheritable to its private files");
    LocalFree(actual);
    HANDLE denied=CreateFileW(directory,FILE_DELETE_CHILD,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,NULL);
    DWORD denied_error=GetLastError();if(denied!=INVALID_HANDLE_VALUE)CloseHandle(denied);
    require(denied==INVALID_HANDLE_VALUE&&denied_error==ERROR_ACCESS_DENIED,"real Modify directory denies FILE_DELETE_CHILD");
    HANDLE allowed=CreateFileW(directory,FILE_LIST_DIRECTORY|FILE_ADD_FILE|FILE_READ_ATTRIBUTES|SYNCHRONIZE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    require(allowed!=INVALID_HANDLE_VALUE,"Modify permits the reduced parent access mask");CloseHandle(allowed);

    copy_template_to(ini);convert(ini,path,sizeof path);
    GPConfig before,after,reloaded;require(gp_config_read(&before,path,error,sizeof error)==0,"read Modify fixture template");
    GPConfigChange change={"Mouse","SensitivityX","111"};
    int result=gp_config_store(path,&before,&change,1,&after,error,sizeof error);
    if(result)fprintf(stderr,"Modify config error: %s\n",error);
    require(result==0,"checked update succeeds under protected Modify");
    require(gp_config_read(&reloaded,path,error,sizeof error)==0&&!strcmp(gp_config_string(&reloaded,"Mouse","SensitivityX"),"111"),"Modify update survives file reload");
    require_no_candidates(directory);
    DWORD baseline_n,current_n;read_bytes(ini,original,sizeof original,&baseline_n);
    const char *failure_text[]={"injected candidate write failure","injected candidate flush failure","injected publication failure"};
    change.value="112";
    for(unsigned point=1;point<=3;point++) {
        gp_config_store_test_fail(point);
        require(gp_config_store(path,&reloaded,&change,1,&after,error,sizeof error)!=0&&strstr(error,failure_text[point-1]),"Modify reaches the injected write/flush/publication failure");
        read_bytes(ini,current,sizeof current,&current_n);
        require(current_n==baseline_n&&!memcmp(original,current,baseline_n),"Modify failure preserves original INI byte for byte");
        require(gp_config_read(&before,path,error,sizeof error)==0&&!strcmp(gp_config_string(&before,"Mouse","SensitivityX"),"111"),"last valid Modify value still reloads after failure");
        require_no_candidates(directory);
    }
    require(gp_config_store(path,&reloaded,&change,1,&after,error,sizeof error)==0,"Modify succeeds again after fault injection resets");
    require(gp_config_read(&before,path,error,sizeof error)==0&&!strcmp(gp_config_string(&before,"Mouse","SensitivityX"),"112"),"final Modify retry persists");
    require_no_candidates(directory);
    require(DeleteFileW(lock_path)&&DeleteFileW(ini)&&RemoveDirectoryW(directory),"private Modify fixture cleaned up without extra rights");
    printf("Protected Modify regression passed: rights=0x%08lx, FILE_DELETE_CHILD denied, update/reload, three atomic failure paths and candidate cleanup\n",rights);
}

typedef struct {HANDLE start;const GPConfig *expected;const char *value;int result;GPConfig out;char error[512];} Writer;
static DWORD WINAPI concurrent_writer(void *opaque){Writer *w=opaque;WaitForSingleObject(w->start,INFINITE);GPConfigChange change={"Mouse","SensitivityX",w->value};w->result=gp_config_store(file,w->expected,&change,1,&w->out,w->error,sizeof w->error);return 0;}
int main(void){
    wchar_t temp[MAX_PATH];DWORD n=GetTempPathW(MAX_PATH,temp);require(n&&n<MAX_PATH,"private temp path");
    _snwprintf(root_w,MAX_PATH,L"%sgpconfig-Ω-%lu",temp,GetCurrentProcessId());root_w[MAX_PATH-1]=0;
    _snwprintf(dir_w,MAX_PATH,L"%s\\profile",root_w);dir_w[MAX_PATH-1]=0;
    _snwprintf(file_w,MAX_PATH,L"%s\\GPoliceNative.ini",dir_w);file_w[MAX_PATH-1]=0;
    _snwprintf(junction_w,MAX_PATH,L"%s\\profile-link",root_w);junction_w[MAX_PATH-1]=0;
    /* Preserve the existing full-access baseline. The separate protected Modify
     * scenario below must not inherit this root's broader access. No project
     * or user-profile ACL is changed. */
    PSECURITY_DESCRIPTOR fixture_sd=NULL;
    HANDLE fixture_token=NULL;DWORD fixture_token_bytes=0;
    require(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&fixture_token)!=0,"fixture owner token");
    GetTokenInformation(fixture_token,TokenUser,NULL,0,&fixture_token_bytes);
    TOKEN_USER *fixture_user=malloc(fixture_token_bytes);
    require(fixture_user&&GetTokenInformation(fixture_token,TokenUser,fixture_user,fixture_token_bytes,&fixture_token_bytes)!=0,"fixture owner SID");
    LPWSTR fixture_sid=NULL;require(ConvertSidToStringSidW(fixture_user->User.Sid,&fixture_sid)!=0,"fixture SID text");
    wchar_t fixture_sddl[256];_snwprintf(fixture_sddl,256,L"D:P(A;OICI;FA;;;%s)",fixture_sid);
    require(ConvertStringSecurityDescriptorToSecurityDescriptorW(fixture_sddl,SDDL_REVISION_1,&fixture_sd,NULL)!=0,"private owner-only fixture ACL");
    LocalFree(fixture_sid);free(fixture_user);CloseHandle(fixture_token);
    SECURITY_ATTRIBUTES fixture_sa={sizeof fixture_sa,fixture_sd,FALSE};
    require(CreateDirectoryW(root_w,&fixture_sa)!=0,"create private root");LocalFree(fixture_sd);require(CreateDirectoryW(dir_w,NULL)!=0,"create private config directory");
    convert(root_w,root,sizeof root);convert(dir_w,dir,sizeof dir);convert(file_w,file,sizeof file);convert(alias_w,alias,sizeof alias);copy_template_to(file_w);
    /* Distinct later blocks must be compared at their real offsets, not against
     * the first block again. Exercise ordinary saves/rollback on an INI >8 KiB. */
    HANDLE padding=CreateFileW(file_w,FILE_APPEND_DATA,0,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    require(padding!=INVALID_HANDLE_VALUE,"open long INI fixture");
    for(unsigned i=0;i<160;i++){char line[96];int n=snprintf(line,sizeof line,"; preserved long-profile row %03u abcdefghijklmnopqrstuvwxyz0123456789\n",i);DWORD written=0;require(WriteFile(padding,line,(DWORD)n,&written,NULL)&&written==(DWORD)n,"append distinct long INI blocks");}
    CloseHandle(padding);
    GPConfig before,after,reloaded;char error[512];require(gp_config_read(&before,file,error,sizeof error)==0,"read existing Unicode config");
    int first=update(&before,"110",&after,error);if(first)fprintf(stderr,"config error: %s\n",error);require(first==0,"first update succeeds");require(!strcmp(gp_config_string(&after,"Mouse","SensitivityX"),"110"),"output reflects committed value");
    require(gp_config_read(&reloaded,file,error,sizeof error)==0&&!strcmp(gp_config_string(&reloaded,"Mouse","SensitivityX"),"110"),"committed file parses again");
    require(update(&after,"120",&before,error)==0,"repeated update succeeds");require(!strcmp(gp_config_string(&before,"Mouse","SensitivityX"),"120"),"repeated output value");
    DWORD original_n,current_n;read_bytes(file_w,original,sizeof original,&original_n);
    const unsigned failures[]={1,2,3};for(unsigned i=0;i<3;i++){gp_config_store_test_fail(failures[i]);require(update(&before,"130",&after,error)!=0,"injected write/flush/publication failure returned");read_bytes(file_w,current,sizeof current,&current_n);require(original_n==current_n&&!memcmp(original,current,original_n),"failed update preserves last valid bytes");}
    require(update(&before,"130",&after,error)==0,"write succeeds after fault hooks reset");
    GPConfigChange change={"Mouse","SensitivityX","140"};require(gp_config_store(file,&before,&change,1,&reloaded,error,sizeof error)!=0,"stale expected value conflict rejected");
    wchar_t lock_w[MAX_PATH];_snwprintf(lock_w,MAX_PATH,L"%s.lock",file_w);lock_w[MAX_PATH-1]=0;
    HANDLE lock=CreateFileW(lock_w,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);require(lock!=INVALID_HANDLE_VALUE,"open lock-conflict fixture");OVERLAPPED ov={0};require(LockFileEx(lock,LOCKFILE_EXCLUSIVE_LOCK|LOCKFILE_FAIL_IMMEDIATELY,0,1,0,&ov)!=0,"take external interprocess file lock");
    require(update(&after,"150",&reloaded,error)!=0,"conflicting exclusive writer is rejected");UnlockFileEx(lock,0,1,0,&ov);CloseHandle(lock);require(update(&after,"150",&reloaded,error)==0,"lock released for next save");
    HANDLE start=CreateEventW(NULL,TRUE,FALSE,NULL);require(start!=NULL,"concurrent writer gate");Writer a={.start=start,.expected=&reloaded,.value="160"},b={.start=start,.expected=&reloaded,.value="170"};
    HANDLE wa=CreateThread(NULL,0,concurrent_writer,&a,0,NULL),wb=CreateThread(NULL,0,concurrent_writer,&b,0,NULL);require(wa&&wb,"concurrent writers start");SetEvent(start);WaitForSingleObject(wa,INFINITE);WaitForSingleObject(wb,INFINITE);CloseHandle(wa);CloseHandle(wb);CloseHandle(start);
    require((a.result==0)+(b.result==0)==1,"one concurrent writer commits and the stale writer is rejected");
    require(gp_config_read(&after,file,error,sizeof error)==0,"read concurrent writer result");
    const char *winner=a.result==0?"160":"170";require(!strcmp(gp_config_string(&after,"Mouse","SensitivityX"),winner),"concurrent result is one complete writer value");reloaded=after;
    read_bytes(file_w,original,sizeof original,&original_n);
    wchar_t command[32768];_snwprintf(command,32768,L"cmd.exe /d /c mklink /J \"%s\" \"%s\"",junction_w,dir_w);command[32767]=0;
    STARTUPINFOW si={.cb=sizeof si};PROCESS_INFORMATION pi={0};require(CreateProcessW(NULL,command,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi)!=0,"create private directory junction process");
    WaitForSingleObject(pi.hProcess,10000);DWORD junction_result=1;GetExitCodeProcess(pi.hProcess,&junction_result);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);require(junction_result==0,"create private directory junction");
    _snwprintf(alias_w,MAX_PATH,L"%s\\GPoliceNative.ini",junction_w);alias_w[MAX_PATH-1]=0;convert(alias_w,alias,sizeof alias);
    GPConfigChange alias_change={"Mouse","SensitivityX","160"};require(gp_config_store(alias,&reloaded,&alias_change,1,&after,error,sizeof error)!=0,"stable reparse-point alias is rejected");
    char missing[1300];snprintf(missing,sizeof missing,"%s\\missing\\file.ini",root);require(gp_config_store(missing,NULL,&change,1,&after,error,sizeof error)!=0,"missing parent rejected");
    /* Apply a deny ACE only to this disposable fixture. This exercises a real
     * Windows access check; restore the original DACL before cleanup. */
    PSECURITY_DESCRIPTOR security=NULL;PACL old_acl=NULL,new_acl=NULL;HANDLE token=NULL;DWORD token_bytes=0;
    require(GetNamedSecurityInfoW(file_w,SE_FILE_OBJECT,DACL_SECURITY_INFORMATION,NULL,NULL,&old_acl,NULL,&security)==ERROR_SUCCESS,"read private config DACL");
    require(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token)!=0,"open current process token");
    GetTokenInformation(token,TokenUser,NULL,0,&token_bytes);TOKEN_USER *user=malloc(token_bytes);require(user&&GetTokenInformation(token,TokenUser,user,token_bytes,&token_bytes)!=0,"read current user SID");
    EXPLICIT_ACCESSW deny={0};deny.grfAccessPermissions=GENERIC_ALL;deny.grfAccessMode=DENY_ACCESS;deny.grfInheritance=NO_INHERITANCE;
    deny.Trustee.TrusteeForm=TRUSTEE_IS_SID;deny.Trustee.TrusteeType=TRUSTEE_IS_USER;deny.Trustee.ptstrName=(LPWSTR)user->User.Sid;
    require(SetEntriesInAclW(1,&deny,old_acl,&new_acl)==ERROR_SUCCESS,"build private deny ACL");
    require(SetNamedSecurityInfoW(file_w,SE_FILE_OBJECT,DACL_SECURITY_INFORMATION,NULL,NULL,new_acl,NULL)==ERROR_SUCCESS,"deny access to private config fixture");
    require(gp_config_store(file,&reloaded,&change,1,&after,error,sizeof error)!=0,"access-denied config update fails");
    require(SetNamedSecurityInfoW(file_w,SE_FILE_OBJECT,DACL_SECURITY_INFORMATION,NULL,NULL,old_acl,NULL)==ERROR_SUCCESS,"restore private config DACL");
    read_bytes(file_w,current,sizeof current,&current_n);require(original_n==current_n&&!memcmp(original,current,original_n),"access-denied update preserves last valid bytes");
    modify_access_scenario(user->User.Sid);
    CloseHandle(token);free(user);LocalFree(new_acl);LocalFree(security);
    /* The checked-store API edits an existing file by contract; first-run file
     * creation remains owned by the template installer, not this transaction. */
    char absent[1200];snprintf(absent,sizeof absent,"%s\\new.ini",dir);require(gp_config_store(absent,NULL,&change,1,&after,error,sizeof error)!=0,"store does not create an invalid empty config");
    RemoveDirectoryW(junction_w);DeleteFileW(lock_w);DeleteFileW(file_w);RemoveDirectoryW(dir_w);RemoveDirectoryW(root_w);
    puts("Windows config-store tests passed (identity, lock, atomic failures and cleanup)");return 0;
}
