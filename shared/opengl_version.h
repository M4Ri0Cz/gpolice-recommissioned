#ifndef GP_OPENGL_VERSION_H
#define GP_OPENGL_VERSION_H
#include <string.h>
#define GP_OPENGL_VERSIONS "auto|1.4|1.5|2.0|2.1|3.0|3.1|3.2|3.3|4.0|4.1|4.2|4.3|4.4|4.5|4.6"
/* Decimal major*10+minor; zero means automatic, -1 means invalid. */
static inline int gp_gl_version_parse(const char *s) {
    if(!strcmp(s,"auto"))return 0;
    if(strlen(s)!=3 || s[1]!='.' || s[2]<'0' || s[2]>'9')return -1;
    const int v=(s[0]-'0')*10+s[2]-'0';
    return (v==14 || v==15 || v==20 || v==21 || (v>=30&&v<=33) || (v>=40&&v<=46))?v:-1;
}
/* Public support tiers. Intermediate API versions retain their capabilities. */
static inline const char *gp_gl_tier_name(int v) {
    return v>=32?"3.2+":v>=21?"2.1":"1.4";
}
static inline int gp_gl_version_glsl(int v) {
    if(v<20)return 0;
    if(v==20)return 110;
    if(v==21)return 120;
    if(v==30)return 130;
    if(v==31)return 140;
    if(v==32)return 150;
    return v*10;
}
#endif
