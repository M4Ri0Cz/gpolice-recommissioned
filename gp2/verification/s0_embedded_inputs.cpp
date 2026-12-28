// Validate the real configure-generated inputs without linking the GP2 runtime.
#include "hud_faces.hpp"
#include "config_template.hpp"
#include "crt_shaders.hpp"
#include "settings_font_data.h"
#include <cstdio>
#include <cstring>
template<std::size_t N> bool face(const unsigned char (&bytes)[N]) {
    return N>256 && (!std::memcmp(bytes,"\0\1\0\0",4)||!std::memcmp(bytes,"OTTO",4)||!std::memcmp(bytes,"ttcf",4));
}
int main() {
    using namespace woj::mission;
    if(sizeof(gp_settings_face)!=104+1024*432||std::memcmp(gp_settings_face,"GPUIF002",8))return 1;
    for(unsigned i=8;i<104;i++)if(!gp_settings_face[i]||gp_settings_face[i]>16)return 2;
    if(!face(hud_faces::kim)||!face(hud_faces::maz)||!face(hud_faces::segments))return 3;
    if(!std::strstr(woj::display::generated::config_template,"[Graphics]"))return 4;
    if(std::strlen(crt_shader::composite)<100||std::strlen(crt_shader::glow)<100)return 5;
    std::puts("S0 generated inputs: settings atlas, three real TTF faces, config and CRT headers valid; no native gameplay claim");
    return 0;
}
