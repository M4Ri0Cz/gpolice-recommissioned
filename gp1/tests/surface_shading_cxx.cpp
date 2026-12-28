// The shared surface header compiles as C++ (Weapons of Justice's language).
#include "../../shared/surface_shading.h"
#include <cstring>
extern "C" int surface_shading_cxx(void){
    static_assert(SURFACE_ELEMENTS_BUILT==0u,"Other consumers must opt into the map lighting");
    if(!std::strstr(GP_SURFACE_HOLD_GLSL,"vec3 surface_hold("))return -1;
    return std::strcmp(surface_element_name(4),"dome")==0&&surface_effects_elements(SURFACE_EFFECTS_HIGH)==0?SURFACE_CLASS_DOME:-1;
}
