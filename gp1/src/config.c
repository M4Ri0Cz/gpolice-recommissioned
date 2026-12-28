#include "config.h"
#include "../../shared/opengl_version.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#ifdef _WIN32
#include <windows.h>
#include <wchar.h>
static FILE *open_config_text(const char *path) {
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,NULL,0);if(!n){errno=EINVAL;return NULL;}
    wchar_t *wide=malloc((size_t)n*sizeof *wide);if(!wide){errno=ENOMEM;return NULL;}
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,wide,n)){free(wide);errno=EINVAL;return NULL;}
    FILE *file=_wfopen(wide,L"r");free(wide);return file;
}
#else
static FILE *open_config_text(const char *path){return fopen(path,"r");}
#endif
struct option {const char *section,*key,*value;char type;long low,high;const char *choices;int active;};
static const struct option schema[]={
#include "config_schema.inc"
};
#define COUNT (sizeof(schema)/sizeof(schema[0]))
_Static_assert(COUNT<=GP_CONFIG_MAX_OPTIONS,"configuration capacity");
static int fail(char *error,size_t size,unsigned line,const char *format,...) {
    char text[256];va_list args;va_start(args,format);vsnprintf(text,sizeof text,format,args);va_end(args);
    if(size)snprintf(error,size,"line %u: %s",line,text);return -1;
}
static char *trim(char *s) {
    while(isspace((unsigned char)*s))s++;
    char *end=s+strlen(s);while(end>s && isspace((unsigned char)end[-1]))*--end=0;
    return s;
}
static int find(const char *section,const char *key) {
    for(size_t i=0;i<COUNT;i++)if(!strcasecmp(section,schema[i].section)&&!strcasecmp(key,schema[i].key))return (int)i;
    return -1;
}
static int allowed(const char *set,const char *value) {
    size_t n=strlen(value);
    for(const char *p=set;*p;) {size_t m=strcspn(p,"|");if(n==m&&!strncasecmp(p,value,n))return 1;p+=m;if(*p)p++;}
    return 0;
}
static int valid(const struct option *o,const char *value) {
    if(!*value||strlen(value)>=GP_CONFIG_VALUE_SIZE)return 0;
    if(o->type=='B')return allowed("true|false|0|1",value);
    if(o->type=='E')return allowed(o->choices,value);
    if(o->type=='D') {
        if(!strcmp(value,"auto"))return 1;
        size_t n=strspn(value,"0123456789abcdef");
        return n==32 && value[n]=='-' && value[n+1] && strspn(value+n+1,"0123456789")==strlen(value+n+1);
    }
    if(o->type=='K') {
        if(strncmp(value,"KEY_",4)||!value[4]||strlen(value)>47)return 0;
        for(const char *p=value+4;*p;p++)if(!(*p>='A'&&*p<='Z')&&!isdigit((unsigned char)*p)&&*p!='_')return 0;
        return 1;
    }
    errno=0;char *end;long n=strtol(value,&end,10);
    return !errno&&end!=value&&!*end&&n>=o->low&&n<=o->high;
}
static int legacy_fallback;
void gp_config_set_legacy_fallback(int enabled) {legacy_fallback=!!enabled;}
int gp_config_legacy_renderer(const GPConfig *config) {
    const char *renderer=gp_config_string(config,"Native","Renderer");
    const int version=gp_gl_version_parse(gp_config_string(config,"Native","OpenGLVersion"));
    return !strcmp(renderer,"legacy") || (version>0 && version<30) ||
           (legacy_fallback && !strcmp(renderer,"opengl") && version==0);
}
int gp_config_validate_opengl(const GPConfig *config,char *error,size_t size) {
    if(!config)return fail(error,size,0,"missing OpenGL configuration");
    if(strcmp(config->values[find("Graphics","ColourDepth")],"32"))
        return fail(error,size,0,"OpenGL requires [Graphics] ColourDepth=32; native 16-bit output is not implemented");
    const char *aspect=config->values[find("Display","AspectRatio")];
    if(strcmp(aspect,"auto")) {
        int width=(int)strtol(config->values[find("Display","GameWidth")],NULL,10);
        int height=(int)strtol(config->values[find("Display","GameHeight")],NULL,10);
        int numerator=!strcmp(aspect,"4:3")?4:16;
        int denominator=!strcmp(aspect,"4:3")?3:!strcmp(aspect,"16:9")?9:10;
        if((int64_t)width*denominator!=(int64_t)height*numerator)
            return fail(error,size,0,"[Display] AspectRatio=%s requires matching GameWidth:GameHeight; got %d:%d",aspect,width,height);
    }
    if(!strcmp(config->values[find("Graphics","TextureFilterMode")],"crisp-anisotropic") &&
       !gp_config_int(config,"Graphics","MipmappedFiltering"))
        return fail(error,size,0,"[Graphics] TextureFilterMode=crisp-anisotropic requires MipmappedFiltering=true");
    if(size)*error=0;return 0;
}
size_t gp_config_diff(const GPConfig *before,const GPConfig *after,GPConfigChange changes[GP_CONFIG_MAX_OPTIONS]) {
    size_t n=0;
    for(size_t i=0;i<COUNT;i++)if(strcmp(before->values[i],after->values[i]))
        changes[n++]=(GPConfigChange){schema[i].section,schema[i].key,after->values[i]};
    return n;
}
void gp_config_defaults(GPConfig *config) {
    memset(config,0,sizeof *config);
    for(size_t i=0;i<COUNT;i++)snprintf(config->values[i],GP_CONFIG_VALUE_SIZE,"%s",schema[i].value);
}
int gp_config_read_stream(GPConfig *config,FILE *file,const char *path,char *error,size_t size) {
    if(!file)return fail(error,size,0,"cannot read %s: invalid stream",path?path:"configuration");
    GPConfig next;gp_config_defaults(&next);
    unsigned char seen[COUNT];memset(seen,0,sizeof seen);
    char line[512],section[80]="";unsigned number=0;int result=0;
    int has_controller_options=0, has_pad_map=0;
    while(fgets(line,sizeof line,file)) {
        number++;if(!strchr(line,'\n')&&!feof(file)){result=fail(error,size,number,"line too long");break;}
        char *p=line;
        if(number==1&&!strncmp(p,"\xef\xbb\xbf",3))p+=3;
        p=trim(p);if(!*p||*p==';'||*p=='#')continue;
        char *comment=strpbrk(p,";#");if(comment)*comment=0;p=trim(p);
        if(*p=='[') {
            char *end=strchr(p,']');if(!end||*trim(end+1)){result=fail(error,size,number,"invalid section");break;}
            *end=0;p=trim(p+1);int known=0;
            for(size_t i=0;i<COUNT;i++)if(!strcasecmp(p,schema[i].section)){known=1;break;}
            if(!known||strlen(p)>=sizeof section){result=fail(error,size,number,"unknown section [%s]",p);break;}
            strcpy(section,p);continue;
        }
        char *equal=strchr(p,'=');if(!equal){result=fail(error,size,number,"expected key = value");break;}
        *equal=0;char *key=trim(p),*value=trim(equal+1);int i=find(section,key);
        if(i<0){result=fail(error,size,number,"unknown option [%s] %s",section,key);break;}
        if(seen[i]){result=fail(error,size,number,"duplicate [%s] %s",section,key);break;}
        /* Older graphics pages allowed 91..100. Load them at the new ceiling
         * instead of refusing to start; the next explicit save persists 90. */
        if(i==find("Camera","FOVDegrees")){
            char *end;errno=0;long degrees=strtol(value,&end,10);
            if(!errno&&end!=value&&!*end&&degrees>90&&degrees<=100)value="90";
        }
        if(!valid(&schema[i],value)){result=fail(error,size,number,"invalid value for [%s] %s",section,key);break;}
        if((!strcmp(schema[i].section,"Controller") && strcmp(schema[i].key,"Device") &&
             strcmp(schema[i].key,"Vibration")) || !strcmp(schema[i].section,"ControllerBindings"))
            has_controller_options=1;
        if(!strcmp(schema[i].section,"PadMap"))has_pad_map=1;
        seen[i]=1;strcpy(next.values[i],value);
        if(schema[i].type=='E'||schema[i].type=='B')for(char *v=next.values[i];*v;v++)*v=(char)tolower((unsigned char)*v);
    }
    if(ferror(file))result=fail(error,size,number,"read failed: %s",strerror(errno));
    if(!result&&!seen[find("Native","ConfigVersion")])result=fail(error,size,number,"[Native] ConfigVersion is required");
    /* Legacy Phosphor controlled the entire replacement. The explicit new
     * master wins; zero intensity must not disable remastered geometry/art. */
    if(!result&&!seen[find("HUD","Remastered")]&&seen[find("HUD","Phosphor")])
        strcpy(next.values[find("HUD","Remastered")],next.values[find("HUD","Phosphor")]);
    /* Effects (13 December 2026) is newer than the saved presets, and for a
     * few hours it was WeaponEffects = original | remastered. An explicit
     * Effects wins. Otherwise the old key is mapped (remastered is now
     * medium); an INI with neither that names the Original preset keeps the
     * original effects, as that preset sets them; every other INI takes the
     * default. Medium needs the full renderer, so a default that lands on
     * the legacy renderer is low (docs/WEAPON-EFFECTS.md#setting). */
    if(!result&&!seen[find("Graphics","Effects")]){
        char *effects=next.values[find("Graphics","Effects")];
        if(seen[find("Graphics","WeaponEffects")])
            strcpy(effects,!strcmp(next.values[find("Graphics","WeaponEffects")],"original")?"original":"medium");
        else if(!strcmp(next.values[find("Graphics","Preset")],"original"))strcpy(effects,"original");
        if(!strcmp(effects,"medium")&&gp_config_legacy_renderer(&next))strcpy(effects,"low");
    }
    /* High (22 December 2026) is newer than the High and Extreme presets,
     * which set medium until then. A file that still names one of them holds
     * the preset's own medium, because any change of Effects afterwards writes
     * Preset = custom. It reads as high, so the player's preset keeps its
     * name (docs/GRAPHICS-MENU.md). */
    if(!result&&!strcmp(next.values[find("Graphics","Effects")],"medium")&&!gp_config_legacy_renderer(&next)&&
       (!strcmp(next.values[find("Graphics","Preset")],"high")||!strcmp(next.values[find("Graphics","Preset")],"extreme")))
        strcpy(next.values[find("Graphics","Effects")],"high");
    /* Explicit Setting wins. Old Enabled=false meant the original projection. */
    if(!result&&!seen[find("Shadows","Setting")]&&seen[find("Shadows","Enabled")])
        strcpy(next.values[find("Shadows","Setting")],gp_config_int(&next,"Shadows","Enabled")?"5":"1");
    if(!result&&!seen[find("Shadows","OpacityPercent")]&&seen[find("Shadows","Opacity")])
        snprintf(next.values[find("Shadows","OpacityPercent")],GP_CONFIG_VALUE_SIZE,"%d",
            (gp_config_int(&next,"Shadows","Opacity")*100+127)/255);
    /* Old INIs with explicit bindings but no profile used the custom layout.
     * A file with no pad preferences gets the same defaults as a fresh install. */
    if(has_controller_options && !seen[find("Controller","Profile")])
        strcpy(next.values[find("Controller","Profile")],"custom");
    if(!seen[find("Controller","StickDeadzone")] && !strcmp(gp_config_string(&next,"Controller","Profile"),"custom"))
        strcpy(next.values[find("Controller","StickDeadzone")],"8000");
    if(has_controller_options && !seen[find("Controller","Enabled")] && strcmp(gp_config_string(&next,"Controller","Profile"),"modern"))
        strcpy(next.values[find("Controller","Enabled")],"false");
    /* Older editable maps used a single selected-weapon trigger. Preserve
     * their implicit cycling controls as well as their explicit assignments. */
    if(has_pad_map && !seen[find("PadMap","FireSecondary")]) {
        strcpy(next.values[find("PadMap","FireSecondary")],"0");
        if(!seen[find("PadMap","WeaponSelectUp")])strcpy(next.values[find("PadMap","WeaponSelectUp")],"73");
        if(!seen[find("PadMap","WeaponSelectDown")])strcpy(next.values[find("PadMap","WeaponSelectDown")],"0");
    }
    if(!result)gp_config_resolve(&next);
    if(!result && !strcmp(gp_config_string(&next,"Native","Renderer"),"reference") &&
       strcmp(gp_config_string(&next,"Native","OpenGLVersion"),"auto"))
        result=fail(error,size,0,"OpenGLVersion requires Renderer=opengl or legacy; reference is diagnostic only");
    if(!result&&strcmp(next.values[find("Native","Renderer")],"reference"))
        result=gp_config_validate_opengl(&next,error,size);
    if(!result){next.loaded=1;*config=next;if(size)*error=0;}
    return result;
}
int gp_config_read(GPConfig *config,const char *path,char *error,size_t size) {
    FILE *file=open_config_text(path);if(!file)return fail(error,size,0,"cannot read %s: %s",path,strerror(errno));
    int result=gp_config_read_stream(config,file,path,error,size);fclose(file);return result;
}
const char *gp_config_string(const GPConfig *config,const char *section,const char *key) {
    int i=find(section,key);return i<0?NULL:config->values[i];
}
int gp_config_set(GPConfig *config,const char *section,const char *key,const char *value,char *error,size_t size) {
    int i=find(section,key);
    if(i<0)return fail(error,size,0,"unknown option [%s] %s",section,key);
    if(!value||!valid(&schema[i],value))return fail(error,size,0,"invalid value for [%s] %s",section,key);
    strcpy(config->values[i],value);
    if(schema[i].type=='E'||schema[i].type=='B')for(char *v=config->values[i];*v;++v)*v=(char)tolower((unsigned char)*v);
    if(size)*error=0;
    return 0;
}
int gp_config_int(const GPConfig *config,const char *section,const char *key) {
    const char *v=gp_config_string(config,section,key);
    if(!v)return 0;if(!strcasecmp(v,"true"))return 1;if(!strcasecmp(v,"false"))return 0;return (int)strtol(v,NULL,10);
}
int gp_config_shadow_softness(const GPConfig *config) {
    return gp_config_int(config,"Shadows","EnableAbandonedSoftShadows")?gp_config_int(config,"Shadows","SoftnessPixels"):0;
}
void gp_config_report(const GPConfig *config,FILE *out) {
    for(size_t i=0;i<COUNT;i++){
        const char *status=schema[i].active==2?"retired":schema[i].active?"active":"pending";
        fprintf(out,"[config] %s [%s] %s=%s\n",status,schema[i].section,schema[i].key,config->values[i]);
    }
}

void gp_config_resolve(GPConfig *c) {
    if(!c||gp_config_int(c,"Native","ConfigVersion")<2)return;
#define S(sec,key,value) gp_config_set(c,sec,key,value,NULL,0)
#define V(sec,key) gp_config_string(c,sec,key)
    S("Display","OutputWidth",V("Display","Width"));S("Display","GameWidth",V("Display","Width"));
    S("Display","OutputHeight",V("Display","Height"));S("Display","GameHeight",V("Display","Height"));
    S("Display","AspectRatio","auto");
    S("Graphics","VSync",strcmp(V("Graphics","VSyncMode"),"off")?"true":"false");
    const char *aa=V("Graphics","AntiAliasing"),*filter=V("Graphics","TextureFilteringMode");
    S("Graphics","ModernAA",!strncmp(aa,"msaa",4)?"msaa":aa);
    S("Graphics","MSAASamples",!strcmp(aa,"msaa4")?"4":"2");
    int mips=!strcmp(filter,"trilinear")||!strncmp(filter,"anisotropic",11);
    S("Graphics","TextureFilterMode",mips?"crisp-anisotropic":!strcmp(filter,"bilinear-original")?"bilinear":filter);
    S("Graphics","MipmappedFiltering",mips?"true":"false");
    S("Graphics","Anisotropy",!strcmp(filter,"anisotropic4")?"4":!strcmp(filter,"anisotropic2")?"2":"1");
    /* Furthest starts with the full projection. The frame hook narrows the
     * city range for the current dome without moving the sky horizon. */
    const int furthest=!gp_config_int(c,"Camera","UnlockedDrawDistance")&&!strcmp(V("Camera","ViewDepth"),"furthest");
    S("Camera","DrawDistanceMode",furthest||gp_config_int(c,"Camera","UnlockedDrawDistance")?"unlimited":
        !strcmp(V("Camera","ViewDepth"),"further")?"atmosphere":"original");
    S("Camera","DrawDistanceScalePercent",V("Camera","FurtherScalePercent"));
    S("Camera","DrawDistanceUnits",furthest?"8388608":V("Camera","UnlockedDistanceUnits"));
    /* The saved styles stay as written; the runtime fields take what this
     * system can show (docs/GRAPHICS-MENU.md#hd-presentation). */
    const int menus=gp_config_menus_shown(c);
    S("HUD","Remastered",gp_config_hud_shown(c)?"true":"false");
    S("Frontend","Enabled",menus?"true":"false");
    S("CRT","Enabled",menus==2?"true":"false");
#undef V
#undef S
}

static unsigned char packs[GP_PACK_COUNT];
static const char *const pack_paths[GP_PACK_COUNT]={"assets/hud/GPoliceHUD.bin","assets/menus/GPoliceMenus.bin",
    "assets/fonts/GPoliceMenuFonts.bin","assets/monitor/GPoliceMonitor.bin"};
static const char *const pack_names[GP_PACK_COUNT]={"HUD pack","Menu pack","Menu font pack","Monitor pack"};
void gp_config_set_pack(int pack,int state) {
    if(pack>=0&&pack<GP_PACK_COUNT&&state>=GP_PACK_PRESENT&&state<=GP_PACK_OFF)packs[pack]=(unsigned char)state;
}
int gp_config_pack(int pack) {return pack>=0&&pack<GP_PACK_COUNT?packs[pack]:GP_PACK_MISSING;}
const char *gp_config_pack_path(int pack) {return pack>=0&&pack<GP_PACK_COUNT?pack_paths[pack]:"";}
static int pack_why(int pack,char *why,size_t size) {
    if(packs[pack]==GP_PACK_PRESENT)return 0;
    if(!why||!size)return 1;
    if(packs[pack]==GP_PACK_OFF)snprintf(why,size,"%s switched off by GP_HUD_PHOSPHOR=0",pack_names[pack]);
    else snprintf(why,size,"%s %s: %s",pack_names[pack],packs[pack]==GP_PACK_DAMAGED?"damaged":"missing",pack_paths[pack]);
    return 1;
}
int gp_config_presentation_unavailable(const GPConfig *c,int menus,int choice,char *why,size_t size) {
    if(why&&size)*why=0;
    if(choice<1)return 0;
    if(!menus)return pack_why(GP_PACK_HUD,why,size);
    /* HD 4:3 needs the menu artwork and its lettering; Recommissioned adds the
     * monitor room and the OpenGL 3.0+ renderer's CRT programs. */
    if(pack_why(GP_PACK_MENUS,why,size)||pack_why(GP_PACK_FONTS,why,size))return 1;
    if(choice<2)return 0;
    if(pack_why(GP_PACK_MONITOR,why,size))return 1;
    if(gp_config_legacy_renderer(c)) {
        if(why&&size)snprintf(why,size,"Recommissioned needs the OpenGL 3.0+ renderer");
        return 1;
    }
    return 0;
}
int gp_config_hud_shown(const GPConfig *c) {
    return !strcmp(gp_config_string(c,"HUD","Style"),"hd")&&!gp_config_presentation_unavailable(c,0,1,NULL,0);
}
int gp_config_menus_shown(const GPConfig *c) {
    const char *style=gp_config_string(c,"Frontend","Style");
    int shown=!strcmp(style,"recommissioned")?2:!strcmp(style,"hd-4x3")?1:0;
    while(shown&&gp_config_presentation_unavailable(c,1,shown,NULL,0))--shown;
    return shown;
}
void gp_config_settle_presentation(GPConfig *c) {
    if(!c)return;
    if(gp_config_int(c,"Native","ConfigVersion")>=2){gp_config_resolve(c);return;}
    /* Schema 1 has no styles. A switch that falls back takes the CRT with it,
     * so the menus are never the original ones inside the monitor. */
    if(gp_config_int(c,"HUD","Remastered")&&gp_config_presentation_unavailable(c,0,1,NULL,0))
        gp_config_set(c,"HUD","Remastered","false",NULL,0);
    if(gp_config_int(c,"Frontend","Enabled")&&gp_config_presentation_unavailable(c,1,1,NULL,0)) {
        gp_config_set(c,"Frontend","Enabled","false",NULL,0);gp_config_set(c,"CRT","Enabled","false",NULL,0);
    }
    if(gp_config_int(c,"CRT","Enabled")&&(packs[GP_PACK_MONITOR]!=GP_PACK_PRESENT||gp_config_legacy_renderer(c)))
        gp_config_set(c,"CRT","Enabled","false",NULL,0);
}
