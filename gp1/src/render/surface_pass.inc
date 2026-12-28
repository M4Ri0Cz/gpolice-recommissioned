/* Surface shading, stage 0 (19 December 2026) and stage 1 (20 December 2026;
 * docs/SURFACE-SHADING.md).
 *
 * The surface elements of the Effects setting are drawn by a stage of the
 * scene program that follows each texture's class (shared/surface_shading.h,
 * catalogue src/render/surface_catalog.h). Stage 0 builds the groundwork and no
 * element: the class at draw time, a second scene program with the stage
 * inserted before fog and haze, the class and layer views, and GPU timers.
 *
 * Without a developer switch, or with GP_SURFACE=off, nothing here makes a GL
 * call: the game compiles today's scene program from today's source and draws
 * exactly as before. With GP_SURFACE set to anything else, or GP_SURFACE_VIEW
 * set, world draws use a second program, built from the same source with
 * checked insertions (surface_source below). If that program cannot be
 * built, today's program stays and the log says why.
 *
 * Only the full renderer (OpenGL 3.0 or later) has the surface program; the
 * legacy renderer never registers classes. GP_SURFACE_TIMERS is independent
 * of the program: it times the world's drawing whichever program draws it.
 *
 * Stage 1 adds:
 *   - the applied Effects level (gp_render_surface_level): with GP_SURFACE
 *     unset the elements are surface_effects_elements(level), the design's
 *     placement limited to what the user has accepted and to what is built,
 *     and here to what the renderer can draw (lamps on every renderer, every
 *     other element only on the full one). A level draws through the program
 *     the switch names for the same elements (surface_variant);
 *   - GP_SURFACE_ALTERNATE=N: both programs are built at open and the whole
 *     surface state (elements, program, the map light's CPU path) switches
 *     on and off every N game frames, for timing within one flight;
 *   - GP_SURFACE_SMOOTH=1: world draws ignore the engine's flat-shading
 *     request, on every renderer (the check that drawing today's flat faces
 *     smooth changes no pixel), and counts the flat-requested world triangles
 *     whose corners differ;
 *   - hold: the tint can be stepped per texel on the full renderer;
 *   - GP_SURFACE_VIEW=light: world pixels show the light alone.
 *
 * Stages 3 to 5 (22 December 2026) add metal, edge, dome and smoke, and one
 * program for each set of elements in use. */
#define GP_SURFACE_MAP_LIGHT 1
#include "../../../shared/surface_shading.h"
#ifndef GL_TIME_ELAPSED
#define GL_TIME_ELAPSED 0x88BF
#endif
#ifndef GL_QUERY_RESULT
#define GL_QUERY_RESULT 0x8866
#endif
#ifndef GL_QUERY_RESULT_AVAILABLE
#define GL_QUERY_RESULT_AVAILABLE 0x8867
#endif
/* The light view is G-Police's for now: the shared header's view numbers
 * stay as stage 0 left them. */
enum { SURFACE_VIEW_LIGHT = 4 };
/* The scene program's uniform locations, kept for both programs so that the
 * alternation can swap programs without asking the driver again. */
typedef struct {
    GLint size,cutout,fog,flat,affine,hud,hud_aa,hud_gain,haze_mode,haze_reveal,emission,ui_emission,emission_mask,surface_class;
} scene_locations;
/* One surface program per element set (22 December 2026). A set of elements
 * has its own source, so a level draws through exactly the program the switch
 * names for the same elements, and pays for nothing else. SURFACE_GENERAL is
 * the program of the views, of GP_SURFACE=none and of GP_SURFACE_RELIEF. */
#define SURFACE_GENERAL 0x80000000u
enum { SURFACE_VARIANTS = 8 };
typedef struct {
    unsigned key;       /* the elements it draws, or SURFACE_GENERAL; 0: free */
    GLuint program;
    GLint stepped_uniform,mask_coords,lit_uniform,phase_uniform;
    int lit;            /* the value last written to surface_lit */
    float phase;        /* and to surface_phase */
    scene_locations loc;
} surface_variant;
enum { SURFACE_DEPTH_UNIT = 5,  /* the world's depth, for smoke */
       SURFACE_LIT_UNIT = 6 };  /* the bloom mask of a metal texture */
static struct {
    int requested;      /* the state's elements or a switch need a surface program */
    int active;         /* r.program is the surface program */
    unsigned elements;  /* SURFACE_* elements in effect while the state is on */
    unsigned listed;    /* GP_SURFACE's list, limited to the built elements and the renderer */
    int named;          /* GP_SURFACE set to none or a list: the switch decides, not the level */
    int off;            /* GP_SURFACE=off */
    int view;           /* SURFACE_VIEW_* */
    int relief,mask_valid;
    GLuint mask;
    int mask_x,mask_z;
    float mask_s,mask_t;
    uint64_t mask_frame;
    int written;        /* the class last written to surface_class */
    GLint class_uniform;
    int stepped;        /* cached filter permission for texel hold */
    float phase;        /* the dome pulse: 0.9 x the game clock's seconds, within one turn */
    int level;          /* the applied Effects level (gp_render_surface_level), -1 before */
    int level_applied;  /* the level surface_choose last worked from */
    int alternate;      /* GP_SURFACE_ALTERNATE: game frames per state, 0 off */
    int state;          /* 1: the surface state is on this frame; 0: today's program and CPU path */
    uint64_t last_present; /* group all begin/end pairs before one swap */
    int smooth;         /* GP_SURFACE_SMOOTH=1 */
    int lamps;          /* the map light's CPU path runs this frame */
    const char *vertex,*fragment; /* today's sources, to build the surface program later */
    GLuint base_program;
    scene_locations base_loc;
    surface_variant variants[SURFACE_VARIANTS],*variant; /* variant: the one in use, or NULL */
    surface_variant *soft; /* the smoke sprites' own program, or NULL */
    int soft_live,soft_on; /* smoke fades this frame; its program is the current one */
    uint64_t smooth_triangles,smooth_unequal;
    uint64_t frames;    /* game frames begun, for the map light's per-frame counts */
    int ui;             /* the cockpit and HUD are being drawn (surface_world_draw) */
    int corners;        /* gp_render_surface_corners: the draws are faces with corner colours */
    uint64_t corner_draws, corner_splits; /* world draws (runs or faces) drawn smooth for corner colours */
} surface;
static void surface_choose(void);
/* GP_SURFACE_ALTERNATE as a number of game frames, 0 when unset or invalid.
 * Read again by the frame log (src/bench_input.c) for its columns. */
int gp_render_surface_alternate_frames(void){
    const char *value=getenv("GP_SURFACE_ALTERNATE");
    if(!value||!*value)return 0;
    char *end=NULL;const long n=strtol(value,&end,10);
    return end&&!*end&&n>=1&&n<=INT_MAX?(int)n:0;
}

/* The developer switches (docs/SURFACE-SHADING.md#switches). A bad value
 * warns and is ignored. Unset, the game draws the elements its Effects level
 * holds (surface_effects_elements). */
static void surface_options(void){
    const int level=surface.level;
    memset(&surface,0,sizeof surface);surface.written=INT_MIN;surface.level=level;surface.level_applied=INT_MIN;surface.state=1;
    const char *value=getenv("GP_SURFACE"),*view=getenv("GP_SURFACE_VIEW");
    if(value&&*value&&!strcmp(value,"off"))surface.off=1;
    if(value&&*value&&strcmp(value,"off")){
        if(!strcmp(value,"none"))surface.requested=surface.named=1;
        else{
            unsigned named=0;int bad=0;const char *p=value;
            while(*p&&!bad){
                size_t n=strcspn(p,",");unsigned i;
                for(i=0;i<SURFACE_ELEMENT_COUNT;i++){const char *name=surface_element_name(i);if(strlen(name)==n&&!strncmp(p,name,n))break;}
                if(i==SURFACE_ELEMENT_COUNT)bad=1;else named|=1u<<i;
                p+=n;if(*p==',')p++;
            }
            if(bad||!named)fprintf(stderr,"[effects] GP_SURFACE accepts off, none or a list of lamps,hold,metal,edge,dome,smoke; ignoring \"%s\"\n",value);
            else{
                surface.requested=surface.named=1;surface.listed=named&SURFACE_ELEMENTS_BUILT;
                for(unsigned i=0;i<SURFACE_ELEMENT_COUNT;i++)if((named&~SURFACE_ELEMENTS_BUILT)&(1u<<i))
                    fprintf(stderr,"[effects] GP_SURFACE: the %s element is not built yet; it draws nothing\n",surface_element_name(i));
            }
        }
    }
    if(view&&*view){
        if(!strcmp(view,"class"))surface.view=SURFACE_VIEW_CLASS;
        else if(!strcmp(view,"layers"))surface.view=SURFACE_VIEW_LAYERS;
        else if(!strcmp(view,"layers2"))surface.view=SURFACE_VIEW_LAYERS2;
        else if(!strcmp(view,"light"))surface.view=SURFACE_VIEW_LIGHT;
        else fprintf(stderr,"[effects] GP_SURFACE_VIEW accepts class, layers, layers2 or light; ignoring \"%s\"\n",view);
        if(surface.view)surface.requested=1;
    }
    const char *alternate=getenv("GP_SURFACE_ALTERNATE");
    surface.alternate=gp_render_surface_alternate_frames();
    if(alternate&&*alternate&&!surface.alternate)
        fprintf(stderr,"[effects] GP_SURFACE_ALTERNATE accepts a number of game frames from 1; ignoring \"%s\"\n",alternate);
    const char *smooth=getenv("GP_SURFACE_SMOOTH");
    if(smooth&&*smooth&&strcmp(smooth,"0")){
        if(!strcmp(smooth,"1")){surface.smooth=1;fprintf(stderr,"[effects] GP_SURFACE_SMOOTH: world draws ignore the flat-shading request\n");}
        else fprintf(stderr,"[effects] GP_SURFACE_SMOOTH accepts 0 or 1; ignoring \"%s\"\n",smooth);
    }
    if(legacy_mode&&surface.requested){
        if(surface.view)fprintf(stderr,"[effects] GP_SURFACE_VIEW needs the full renderer; ignored on the legacy renderer\n");
        surface.view=0;
        fprintf(stderr,"[effects] Surface shading: the legacy renderer has no surface program; only the map light (lamps) is drawn there\n");
        surface.requested=0;
    }
    /* Everything but the map light is per-pixel work for the full renderer. */
    if(legacy_mode&&(surface.listed&~(unsigned)SURFACE_LAMPS)){
        for(unsigned i=0;i<SURFACE_ELEMENT_COUNT;i++)if((surface.listed&~(unsigned)SURFACE_LAMPS)&(1u<<i))
            fprintf(stderr,"[effects] The %s element needs the full renderer; it is off on the legacy renderer\n",surface_element_name(i));
        surface.listed&=SURFACE_LAMPS;
    }
    const char *relief=getenv("GP_SURFACE_RELIEF");
    if(relief&&*relief&&strcmp(relief,"off")&&surface.named&&(surface.listed&SURFACE_LAMPS)&&!surface.view){
        if(legacy_mode)fprintf(stderr,"[surface] GP_SURFACE_RELIEF needs the full renderer\n");
        else if(!strcmp(relief,"walls"))surface.relief=1;
        else if(!strcmp(relief,"ground"))surface.relief=2;
        else if(!strcmp(relief,"both"))surface.relief=3;
        else if(!strcmp(relief,"contact"))surface.relief=7;
        else fprintf(stderr,"[surface] GP_SURFACE_RELIEF accepts off, walls, ground, contact or both\n");
        if(surface.relief)surface.requested=1;
    }
    if(surface.alternate)fprintf(stderr,"[effects] GP_SURFACE_ALTERNATE=%d: the surface state switches on and off every %d game frames (frame log column surface_state)\n",surface.alternate,surface.alternate);
}
/* Replace the one occurrence of `from` in `text`; NULL if it is not there
 * exactly once. The caller frees the result. */
static char *surface_replace(char *text,const char *from,const char *to){
    if(!text)return NULL;
    char *at=strstr(text,from);
    if(!at||strstr(at+1,from)){free(text);return NULL;}
    size_t head=(size_t)(at-text),from_n=strlen(from),to_n=strlen(to),tail=strlen(at+from_n);
    char *out=malloc(head+to_n+tail+1);
    if(out){memcpy(out,text,head);memcpy(out+head,to,to_n);memcpy(out+head+to_n,at+from_n,tail+1);}
    free(text);return out;
}
/* The program that draws a set of elements. */
static unsigned surface_key(unsigned elements){
    if(surface.view||surface.relief)return SURFACE_GENERAL;
    return elements?elements:SURFACE_GENERAL;
}
/* Only programs with the map light read the flat-face bit in a mixed batch. */
static int surface_mixed_key(unsigned key){return !(key&SURFACE_GENERAL)&&(key&SURFACE_LAMPS);}
static int surface_mixed_program(void){return surface.variant&&surface_mixed_key(surface.variant->key);}
/* What the draw flags of a program with metal, edge, dome or smoke mean. */
enum { DRAW_HOLD = 1, DRAW_METAL = 2, DRAW_DOME = 4, DRAW_SMOKE = 8, DRAW_SMOKE_ADDED = 16 };
/* Stages 3 and 4: the elements that need a pixel's place in the world. The
 * position from the eye comes from the inverse projection and the unclipped W
 * that the world haze uses, moved to the texel's centre as held light is.
 * Metal gains light only, before fog and haze, and not in the texels the
 * bloom mask marks as lit. The emission is still taken from today's colour.
 * Scale the ray before the matrix turns it, not after: NVIDIA 580.196.07
 * returned a height of zero for matrix*ray*scale where only the height is
 * used, as the dome alone does, so its pulse never climbed (24 December 2026;
 * tests/dome_lattice_pixels.c). */
static char *surface_lit_source(char *s,unsigned key,int flat){
    char main_text[1400],stage[1800];
    s=surface_replace(s,"#version 130\n","#version 130\nuniform int surface_class;uniform int surface_lit;uniform sampler2D surface_lit_mask;uniform float surface_phase;\n"
        GP_SURFACE_HOLD_GLSL GP_SURFACE_METAL_GLSL);
    snprintf(main_text,sizeof main_text,"void main(){\n"
        " vec2 suv=affine_texture!=0?affinecoord:texcoord;\n"
        " vec2 ux,uy;vec3 tx,ty,sp,sx,sy;\n"
        " if(surface_class!=0){ux=dFdx(suv);uy=dFdy(suv);%s}\n"
        " if((surface_class&%d)!=0){\n"
        "  vec2 p=(gl_FragCoord.xy-haze_viewport.xy)*haze_viewport.zw;\n"
        "  sp=haze_inverse*(vec3((p.x-haze_projection.x)*2./haze_projection.z,(haze_projection.y-p.y)*2./haze_projection.w,1.)*(16./gl_FragCoord.w));\n"
        "  sx=dFdx(sp);sy=dFdy(sp);\n"
        " }\n",key&SURFACE_HOLD?"tx=dFdx(tint.rgb);ty=dFdy(tint.rgb);":"",DRAW_METAL|DRAW_DOME);
    s=surface_replace(s,"void main(){\n",main_text);
    int n=snprintf(stage,sizeof stage,"vec3 lit=c.rgb;");
    if(key&SURFACE_HOLD)n+=snprintf(stage+n,sizeof stage-n,"if((surface_class&%d)!=0%s)lit=texel.rgb*surface_hold(tint.rgb,tx,ty,suv,ux,uy,vec2(textureSize(image,0)),1);",
        DRAW_HOLD,flat?"&&face_flat==0":"");
    n+=snprintf(stage+n,sizeof stage-n,"if((surface_class&%d)!=0){float near;vec2 at=texel_step(suv,ux,uy,vec2(textureSize(image,0)),near);vec3 sq=sp+sx*at.x+sy*at.y;",DRAW_METAL|DRAW_DOME);
    if(key&(SURFACE_METAL|SURFACE_EDGE))n+=snprintf(stage+n,sizeof stage-n,
        "if((surface_class&%d)!=0&&(surface_lit==0||texture(surface_lit_mask,suv).r==0.)){"
        "vec3 sn=surface_normal(sx,sy,sp),sv=-normalize(sq);%s%s}",DRAW_METAL,
        key&SURFACE_METAL?"lit+=surface_glint(texel.rgb,sn,sv,vec3(0.,1.,0.));":"",
        key&SURFACE_EDGE?"lit+=surface_edge(sn,sv,.035);":"");
    if(key&SURFACE_DOME)n+=snprintf(stage+n,sizeof stage-n,
        "if((surface_class&%d)!=0)lit=c.rgb*(1.+.22*levels(max(0.,sin((haze_model.x+sq.y)/9000.-surface_phase)),4.));",DRAW_DOME);
    n+=snprintf(stage+n,sizeof stage-n,"}vec3 base=mix(fog.rgb,lit,fog.a);");
    if(n>=(int)sizeof stage){free(s);return NULL;}
    return surface_replace(s,"vec3 base=mix(fog.rgb,c.rgb,fog.a);",stage);
}
/* Stage 5: a smoke or steam sprite fades out where it comes close to the
 * surface behind it (docs/SHADERS-DESIGN.md#brief-5). Both depths become
 * distances along the view in world units, the scene's from a copy of the
 * finished world's depth (smoke_depth). The fade is half the sprite's
 * half-size, a quarter of its side. The side comes from how fast the position
 * and the texture coordinate change across the pixel: each of these sprites is
 * one square that shows its texture once, from 0 to its last texel (15/16 or
 * 63/64 of it). An alpha-blended sprite loses opacity, in the emission too,
 * where it then hides less glow; one that is added whole loses its colour. */
static char *surface_smoke_source(char *s){
    s=surface_replace(s,"#version 130\n","#version 130\nuniform sampler2D surface_depth;\n");
    /* After the haze uniforms, which it uses. */
    s=surface_replace(s,"void main(){\n",
        "float smoke_soft(vec2 uv){\n"
        "    vec2 p=(gl_FragCoord.xy-haze_viewport.xy)*haze_viewport.zw;\n"
        "    float z=16./gl_FragCoord.w;\n"
        "    vec3 at=haze_inverse*vec3((p.x-haze_projection.x)*2./haze_projection.z,(haze_projection.y-p.y)*2./haze_projection.w,1.)*z;\n"
        "    vec3 ax=dFdx(at),ay=dFdy(at);vec2 ux=dFdx(uv),uy=dFdy(uv);\n"
        "    float det=ux.x*uy.y-uy.x*ux.y;\n"
        "    float side=det==0.?0.:length((ax*uy.y-ay*ux.y)/det)*(1.-1./float(textureSize(image,0).x));\n"
        "    float scene=16./mix(1./haze_depth.x,1./haze_depth.y,texelFetch(surface_depth,ivec2(gl_FragCoord.xy),0).r);\n"
        "    float gap=(scene-z)*length(haze_inverse[2]);\n"
        "    return side>0.?clamp(gap/(.25*side),0.,1.):float(gap>0.);\n"
        "}\n"
        "void main(){\n"
        " float soft=(surface_class&24)!=0?smoke_soft(affine_texture!=0?affinecoord:texcoord):1.;\n");
    if(s&&!strstr(s,"uniform int surface_class;"))s=surface_replace(s,"#version 130\n","#version 130\nuniform int surface_class;\n");
    s=surface_replace(s,"vec4 c=texel*(flat_shading!=0?flat_tint:tint);",
        "vec4 c=texel*(flat_shading!=0?flat_tint:tint);if((surface_class&8)!=0)c.a*=soft;");
    return surface_replace(s,"output_emission=vec4(0,0,0,c.a);",
        "if((surface_class&16)!=0)output_colour.rgb*=soft;output_emission=vec4(0,0,0,c.a);");
}
/* Today's fragment source with the stage. The views act on the finished
 * colour, after fog and haze, so that they show a class or a count and not a
 * fogged one; in the layer views, fragments outside the world are not drawn. */
static char *surface_source(const char *fragment,unsigned key){
    if(!(key&SURFACE_GENERAL)&&(key&SURFACE_SMOKE)&&(key&~(unsigned)SURFACE_SMOKE))
        /* The set without smoke first: the smoke stage touches none of its lines. */
        return surface_smoke_source(surface_source(fragment,key&~(unsigned)SURFACE_SMOKE));
    char *s=malloc(strlen(fragment)+1);if(!s)return NULL;strcpy(s,fragment);
    if(key==SURFACE_SMOKE)return surface_smoke_source(s);
    if(surface.relief){
        /* Eligibility is uniform per draw. Reconstruct the fragment position
         * with the same inverse projection and unclipped W as world haze. */
        s=surface_replace(s,"#version 130\n","#version 130\n"
            "uniform int surface_class;uniform sampler2D shadow_map;uniform vec4 shadow_grid;\n"
            GP_SURFACE_HOLD_GLSL);
        s=surface_replace(s,"void main(){\n","void main(){\n"
            " vec2 suv=affine_texture!=0?affinecoord:texcoord;\n"
            " vec2 ux,uy;vec3 tx,ty;float shade=0.;\n"
            " if((surface_class&1)!=0){ux=dFdx(suv);uy=dFdy(suv);tx=dFdx(tint.rgb);ty=dFdy(tint.rgb);}\n"
            " if((surface_class&2)!=0){\n"
            "  vec2 p=(gl_FragCoord.xy-haze_viewport.xy)*haze_viewport.zw;\n"
            "  vec3 ray=haze_inverse*vec3((p.x-haze_projection.x)*2./haze_projection.z,(haze_projection.y-p.y)*2./haze_projection.w,1.);\n"
            "  vec2 uv=(ray.xz*(16./gl_FragCoord.w)+shadow_grid.xy)*shadow_grid.zw;\n"
            "  shade=texture(shadow_map,uv).r;\n"
            " }\n");
        return surface_replace(s,"vec3 base=mix(fog.rgb,c.rgb,fog.a);",
            "vec3 lit=c.rgb;"
            "if((surface_class&1)!=0)lit=texel.rgb*surface_hold(tint.rgb,tx,ty,suv,ux,uy,vec2(textureSize(image,0)),1);"
            "if((surface_class&4)!=0){float b=max(tint.r,max(tint.g,tint.b));"
            "float gain=mix(.65,1.72,smoothstep(.28,.99,b));"
            "float peak=clamp(max(lit.r,max(lit.g,lit.b)),0.,1.);"
            "lit*=gain/(1.+(gain-1.)*peak);}"
            /* A shallow dip in a brightly lit, nearly neutral courtyard
             * used to read as a second, very soft shadow. Compress only
             * the remaining headroom before applying the silhouette. */
            "if((surface_class&2)!=0){float low=min(tint.r,min(tint.g,tint.b));"
            "lit+=max(texel.rgb-lit,vec3(0.))*(.84*smoothstep(.38,.72,low));}"
            "vec3 base=mix(fog.rgb,lit*(1.-shade),fog.a);");
    }

    /* The lamps-only program needs just the vertex tint. */
    if(key==SURFACE_LAMPS)return s;
    if(!(key&SURFACE_GENERAL)){
        /* A flat primitive has zero tint derivatives. No eligible texel on
         * it can be stepped. The single uniform is constant across the draw,
         * so derivatives still execute in uniform flow before any discard. */
        const int flat=surface_mixed_key(key);
        if(key&(SURFACE_METAL|SURFACE_EDGE|SURFACE_DOME))return surface_lit_source(s,key,flat);
        s=surface_replace(s,"#version 130\n","#version 130\nuniform int surface_class;\n" GP_SURFACE_HOLD_GLSL);
        s=surface_replace(s,"void main(){\n","void main(){\n"
            " vec2 suv=affine_texture!=0?affinecoord:texcoord;\n"
            " vec2 ux,uy;vec3 tx,ty;\n"
            " if(surface_class==1){ux=dFdx(suv);uy=dFdy(suv);tx=dFdx(tint.rgb);ty=dFdy(tint.rgb);}\n");
        return surface_replace(s,"vec3 base=mix(fog.rgb,c.rgb,fog.a);",flat?
            "vec3 lit=c.rgb;"
            "if(surface_class==1&&face_flat==0)lit=texel.rgb*surface_hold(tint.rgb,tx,ty,suv,ux,uy,vec2(textureSize(image,0)),1);"
            "vec3 base=mix(fog.rgb,lit,fog.a);":
            "vec3 lit=c.rgb;"
            "if(surface_class==1)lit=texel.rgb*surface_hold(tint.rgb,tx,ty,suv,ux,uy,vec2(textureSize(image,0)),1);"
            "vec3 base=mix(fog.rgb,lit,fog.a);");
    }
    s=surface_replace(s,"#version 130\n","#version 130\nuniform int surface_class;uniform int surface_view;uniform int surface_elements;\n"
        GP_SURFACE_VIEW_GLSL GP_SURFACE_HOLD_GLSL
        "uniform int surface_stepped;\n");
    /* Derivatives are undefined after divergent discard. Take them before
     * the layer mask, HUD return and alpha test, using the actual sampler UV. */
    s=surface_replace(s,"void main(){\n","void main(){\n"
        " vec2 suv=affine_texture!=0?affinecoord:texcoord;\n"
        " vec3 st=(flat_shading!=0?flat_tint:tint).rgb;\n"
        " vec2 ux=dFdx(suv),uy=dFdy(suv);vec3 tx=dFdx(st),ty=dFdy(st);\n"
        " if((surface_view==2||surface_view==3)&&surface_class<0)discard;\n");
    /* Only matte, metal and panes. Leave c intact for bloom and alpha. */
    s=surface_replace(s,"vec3 base=mix(fog.rgb,c.rgb,fog.a);",
        "vec3 lit=c.rgb;"
        "if((surface_elements&2)!=0&&surface_class>=1&&surface_class<=3){"
        "st=surface_hold(st,tx,ty,suv,ux,uy,vec2(textureSize(image,0)),surface_stepped);"
        "lit=texel.rgb*st;}"
        "vec3 base=mix(fog.rgb,lit,fog.a);");
    s=surface_replace(s,"texcoord).r;}\n}",
        "texcoord).r;}\n if(surface_view!=0&&surface_class>=0){if(surface_view==1)output_colour.rgb=surface_class_view(surface_class,texel.rgb);"
        /* The light view: the tint that multiplies the texel, unfogged. */
        "else if(surface_view==4)output_colour=vec4(st,c.a);"
        "else output_colour=vec4(surface_layer_view(surface_class,surface_view==3),1.0);}\n}");
    return s;
}
static void scene_uniforms(void);
static void scene_save(scene_locations *l){
    *l=(scene_locations){r.size_uniform,r.cutout_uniform,r.fog_uniform,r.flat_uniform,r.affine_uniform,r.hud_uniform,r.hud_aa_uniform,
        r.hud_gain_uniform,haze_mode_uniform,haze_reveal_uniform,emission_uniform,ui_emission_uniform,emission_mask_uniform,surface.class_uniform};
}
static void scene_load(const scene_locations *l){
    r.size_uniform=l->size;r.cutout_uniform=l->cutout;r.fog_uniform=l->fog;r.flat_uniform=l->flat;r.affine_uniform=l->affine;
    r.hud_uniform=l->hud;r.hud_aa_uniform=l->hud_aa;r.hud_gain_uniform=l->hud_gain;haze_mode_uniform=l->haze_mode;haze_reveal_uniform=l->haze_reveal;
    emission_uniform=l->emission;ui_emission_uniform=l->ui_emission;emission_mask_uniform=l->emission_mask;surface.class_uniform=l->surface_class;
}
/* Build the program of an element set beside today's, or log why not. At
 * open, and when an applied level first needs it (never during flight: levels
 * change only in the options menu). Leaves the current program current. */
static surface_variant *surface_build(unsigned key){
    surface_variant *v=NULL;
    for(unsigned i=0;i<SURFACE_VARIANTS;i++){
        if(surface.variants[i].key==key)return &surface.variants[i];
        if(!surface.variants[i].key&&!v)v=&surface.variants[i];
    }
    if(legacy_mode||!surface.base_program||!surface.fragment||!v)return NULL;
    char saved[sizeof r.error];memcpy(saved,r.error,sizeof saved);
    const char *reason=NULL;
    char *source=surface_source(surface.fragment,key);
    char *vertex=NULL;
    if(source&&surface_mixed_key(key)){
        /* Input reciprocal W is strictly positive. The batch may mark a
         * flat primitive on its private copy. Restore the exact magnitude
         * before projection and carry that mark flat across the triangle. */
        vertex=malloc(strlen(surface.vertex)+1);
        if(vertex)strcpy(vertex,surface.vertex);
        vertex=surface_replace(vertex,"void main(){float w=1.0/position.w;",
            "flat out int face_flat;void main(){face_flat=int(position.w<0.0);float w=1.0/abs(position.w);");
        source=surface_replace(source,"uniform int flat_shading;",
            "uniform int flat_shading;flat in int face_flat;");
        source=surface_replace(source,"flat_shading!=0?flat_tint:tint",
            "(flat_shading!=0||face_flat!=0)?flat_tint:tint");
        if(!vertex){free(source);source=NULL;}
    }
    GLuint program=0;
    if(!source)reason="the scene program's source no longer has the expected insertion points";
    else{
        GLuint vs=shader(GL_VERTEX_SHADER,vertex?vertex:surface.vertex),fs=shader(GL_FRAGMENT_SHADER,source);
        if(vs&&fs){
            program=gl_CreateProgram();gl_AttachShader(program,vs);gl_AttachShader(program,fs);link_program(program);
            GLint ok=0;gl_GetProgramiv(program,GL_LINK_STATUS,&ok);
            if(!ok){char log[400];gl_GetProgramInfoLog(program,sizeof log,NULL,log);snprintf(r.error,sizeof r.error,"link: %s",log);gl_DeleteProgram(program);program=0;}
        }
        if(vs)gl_DeleteShader(vs);
        if(fs)gl_DeleteShader(fs);
        if(!program)reason=r.error;
    }
    free(vertex);free(source);
    if(!program){
        fprintf(stderr,"[effects] Surface program is off: %s\n",reason);
        memcpy(r.error,saved,sizeof saved);while(gl_GetError()!=GL_NO_ERROR){}
        surface.view=0;return NULL;
    }
    /* Its uniform locations, and the values today's program was given once. */
    const GLuint current=r.program;scene_locations kept;scene_save(&kept);
    r.program=program;scene_uniforms();
    gl_UseProgram(program);gl_Uniform1i(gl_GetUniformLocation(program,"image"),0);
    surface.class_uniform=gl_GetUniformLocation(program,"surface_class");
    v->stepped_uniform=gl_GetUniformLocation(program,"surface_stepped");
    v->lit_uniform=gl_GetUniformLocation(program,"surface_lit");
    v->phase_uniform=gl_GetUniformLocation(program,"surface_phase");
    v->lit=0;v->phase=0;
    if(!(key&SURFACE_GENERAL)&&(key&(SURFACE_METAL|SURFACE_EDGE)))gl_Uniform1i(gl_GetUniformLocation(program,"surface_lit_mask"),SURFACE_LIT_UNIT);
    if(!(key&SURFACE_GENERAL)&&(key&SURFACE_SMOKE))gl_Uniform1i(gl_GetUniformLocation(program,"surface_depth"),SURFACE_DEPTH_UNIT);
    gl_Uniform1i(gl_GetUniformLocation(program,"surface_view"),surface.view);
    gl_Uniform1i(gl_GetUniformLocation(program,"surface_elements"),(GLint)surface.elements);
    if(surface.relief){
        v->mask_coords=gl_GetUniformLocation(program,"shadow_grid");
        gl_Uniform1i(gl_GetUniformLocation(program,"shadow_map"),7);
    }
    gl_Uniform1i(surface.class_uniform,-1);
    scene_save(&v->loc);
    r.program=current;scene_load(&kept);gl_UseProgram(current);
    v->program=program;v->key=key;
    return v;
}
/* Make the frame's program and CPU path those of its state: on, the
 * selected elements and the surface program when they need it; off, today's
 * program and today's CPU path. A switch of programs forgets every cached
 * uniform value, so neither program inherits the other's. */
static void surface_program(GLuint program,const scene_locations *loc){
    if(!program||program==r.program)return;
    r.program=program;scene_load(loc);
    haze.last_mode=-1;haze.reveal_set=-1;
    surface.written=INT_MIN;surface.stepped=-1;
}
static void surface_world_program(void){
    surface_program(surface.active?surface.variant->program:surface.base_program,surface.active?&surface.variant->loc:&surface.base_loc);
    surface.soft_on=0;
}
static void surface_state_apply(void){
    surface.lamps=surface.state&&(surface.elements&SURFACE_LAMPS);
    if(legacy_mode)return;
    surface.active=surface.state&&surface.requested&&surface.variant;
    surface.soft_live=surface.state&&surface.soft;
    surface_world_program();
}
/* The elements while the state is on: the switch's list, otherwise the
 * level's, limited to the built elements and to what the renderer draws. */
static void surface_choose(void){
    unsigned e=surface.off?0u:surface.named?surface.listed:surface_effects_elements(surface.level);
    if(legacy_mode&&(e&~(unsigned)SURFACE_LAMPS)){
        if(!surface.named)for(unsigned i=0;i<SURFACE_ELEMENT_COUNT;i++)if((e&~(unsigned)SURFACE_LAMPS)&(1u<<i))
            fprintf(stderr,"[effects] The %s element needs the full renderer; it is off on the legacy renderer\n",surface_element_name(i));
        e&=SURFACE_LAMPS;
    }
    /* The switch, a view, the relief trial and a level's elements need their
     * program. The map light alone can fall back to today's program (one draw
     * for each kind of shading); every other element needs its own. The smoke
     * edges are in a program that only the smoke sprites use, so the world's
     * is the set without them (22 December 2026). */
    const unsigned world=e&~(unsigned)SURFACE_SMOKE;
    surface.requested=!legacy_mode&&(surface.view||surface.relief||world||(surface.named&&!e));
    surface.variant=surface.soft=NULL;
    if(surface.requested){
        surface.variant=surface_build(surface_key(world));
        if(!surface.variant){e&=SURFACE_LAMPS;surface.requested=0;}
    }
    if((e&SURFACE_SMOKE)&&!legacy_mode&&!surface.view&&!surface.relief){
        /* With the map light it reads the flat-face mark of a mixed batch too. */
        surface.soft=surface_build(SURFACE_SMOKE|(world&SURFACE_LAMPS));
        if(!surface.soft)e=world;
    }
    if(surface.variant&&(surface.variant->key&SURFACE_GENERAL)){
        const GLuint program=surface.variant->program;
        gl_UseProgram(program);gl_Uniform1i(gl_GetUniformLocation(program,"surface_elements"),(GLint)e);
        gl_UseProgram(r.program);
    }
    const int changed=e!=surface.elements||surface.level_applied==INT_MIN;
    surface.elements=e;surface.level_applied=surface.level;
    surface_state_apply();
    if(changed&&(e||surface.requested||surface.alternate)){
        static const char *const views[]={"none","class","layers","layers2","light"};
        char names[64]="";
        for(unsigned i=0;i<SURFACE_ELEMENT_COUNT;i++)if(e&(1u<<i)){if(*names)strcat(names,",");strcat(names,surface_element_name(i));}
        /* "Surface program on" as at stage 0 (CTest native-batch-pixels-surface-* looks for it). */
        fprintf(stderr,"[effects] Surface %s: elements=%s view=%s (%s)\n",surface.requested||surface.soft?"program on":"shading in today's program",
            *names?names:"none",views[surface.view],surface.named?"GP_SURFACE":surface.off?"off":"Effects level");
    }
}
/* Called once at open, after today's program is ready. */
static unsigned surface_generation;
static void surface_open(const char *vertex,const char *fragment){
    ++surface_generation;
    surface.vertex=vertex;surface.fragment=fragment;
    surface.base_program=r.program;surface.class_uniform=-1;scene_save(&surface.base_loc);
    if(surface.alternate&&!legacy_mode&&!surface.requested)surface_build(SURFACE_GENERAL);
    surface_choose();
}
/* The level the options menu applied; it takes effect at the next frame. */
void gp_render_surface_level(int level){surface.level=level;}
/* The game clock in milliseconds, which stands still on pause: the dome pulse
 * climbs by 0.9 radians a second (docs/SHADERS-DESIGN.md#brief-4). Reduced to
 * one turn here, in double precision. */
void gp_render_surface_clock(uint32_t ms){surface.phase=(float)fmod(ms*.0009,6.283185307179586);}
/* Each frame's start, before anything is drawn: apply a new level, and
 * under GP_SURFACE_ALTERNATE choose the game frame's state. */
static void surface_frame_begin(gp_render_phase phase){
    if(surface.soft_on)surface_world_program(); /* a frame that ended on smoke */
    if(surface.level!=surface.level_applied)surface_choose();
    surface.ui=phase!=GP_RENDER_GAME;surface.corners=0;
    /* A standalone clear can begin and end a scene before the world in
     * the same presentation. Both passes must use the same lamp state,
     * frame number and timer label, including when alternating every frame. */
    if(phase!=GP_RENDER_GAME||(surface.frames&&surface.last_present==r.info.presented_frames))return;
    surface.last_present=r.info.presented_frames;
    ++surface.frames;
    if(surface.smooth&&surface.frames%1800==0)
        fprintf(stderr,"[effects] GP_SURFACE_SMOOTH: %llu flat-requested world primitives drawn smooth, %llu with differing corner colours\n",
            (unsigned long long)surface.smooth_triangles,(unsigned long long)surface.smooth_unequal);
    if(surface.frames%1800==0)surface_corner_log("so far");
    if(!surface.alternate)return;
    const int state=((surface.frames-1)/(unsigned)surface.alternate)%2==0;
    if(state!=surface.state){surface.state=state;surface_state_apply();}
}
int gp_render_surface_state(void){return surface.alternate?surface.state:-1;}
uint64_t gp_render_surface_frame(void){return surface.frames;}
int gp_render_surface_lamps(void){return surface.lamps&&!surface.ui;}
/* After the render thread has stopped: the program that is not current. */
static void soft_smoke_close(void);
static void surface_close(void){
    soft_smoke_close();
    if(surface.mask)gl_DeleteTextures(1,&surface.mask);
    surface.mask=0;surface.mask_valid=0;
    if(gl_DeleteProgram){
        for(unsigned i=0;i<SURFACE_VARIANTS;i++)if(surface.variants[i].program&&surface.variants[i].program!=r.program)
            gl_DeleteProgram(surface.variants[i].program);
        if(surface.base_program&&surface.base_program!=r.program)gl_DeleteProgram(surface.base_program);
    }
    if(surface.smooth)fprintf(stderr,"[effects] GP_SURFACE_SMOOTH: %llu flat-requested world primitives drawn smooth, %llu with differing corner colours\n",
        (unsigned long long)surface.smooth_triangles,(unsigned long long)surface.smooth_unequal);
    surface_corner_log("at close");
    memset(surface.variants,0,sizeof surface.variants);surface.variant=surface.soft=NULL;surface.soft_live=surface.soft_on=0;
    surface.base_program=0;surface.active=0;
}
/* The world, not the cockpit and HUD: surface.ui follows bloom.ui (set at the
 * frame's start and at gp_render_bloom_world_end), which the legacy renderer
 * never resets. */
static int surface_world_draw(const gp_render_material *m){
    return r.frame_phase==GP_RENDER_GAME&&!surface.ui&&m->hud_width<=0;
}
void gp_render_surface_corners(int on){surface.corners=surface.relief?on:!!on;}
static void surface_world_end(void){surface.ui=1;}
static void surface_corner_log(const char *when){
    if(surface.lamps||surface.corner_draws)
        fprintf(stderr,"[effects] lamps %s: %llu world draws (runs or faces) drawn smooth for corner colours, %llu extra batch breaks\n",when,(unsigned long long)surface.corner_draws,(unsigned long long)surface.corner_splits);
}
/* GP_SURFACE_SMOOTH=1: a world draw's flat-shading request is dropped. The
 * primitives whose corners differ are counted: only they could change. With
 * the map light, only the faces it gives corner colours drop it. */
static void surface_smooth_count(GLenum primitive,const gp_render_vertex *vertices,const uint32_t *indices,size_t index_count){
    const size_t group=primitive==GL_LINES?2:3;
    for(size_t i=0;i+group<=index_count;i+=group){
        const uint8_t *a=vertices[indices[i]].rgba;int differ=0;
        for(size_t k=1;k<group;k++)differ|=memcmp(a,vertices[indices[i+k]].rgba,4)!=0;
        surface.smooth_triangles++;surface.smooth_unequal+=differ;
    }
}
/* Only the faces supplied with corner colours drop the flat request (docs/SHADERS-DESIGN.md#brief-1b). */
static int surface_smooth_on(void){return surface.smooth||surface.corners;}
static const gp_render_material *surface_smooth(const gp_render_material *m,gp_render_material *copy,GLenum primitive,
                                                const gp_render_vertex *vertices,const uint32_t *indices,size_t index_count){
    if(!surface_smooth_on()||!m->flat_shading||!surface_world_draw(m))return m;
    if(surface.smooth&&vertices&&indices)surface_smooth_count(primitive,vertices,indices,index_count);
    if(surface.corners)surface.corner_draws++;
    *copy=*m;copy->flat_shading=0;copy->lamp_surface=surface.relief?surface.corners:0;return copy;
}
/* A class the user has not confirmed yet is seen by the developer switches
 * only, and there only when they name an element no level draws yet or ask
 * for a view. So GP_SURFACE=lamps,hold stays the picture an Effects level
 * draws with the same elements, which treats the texture as unreviewed. */
static int surface_class_of(const image *im){
    const int k=im->surface_class;
    const int open=(surface.named&&(surface.listed&~(unsigned)(SURFACE_ELEMENTS_ACCEPTED|SURFACE_ELEMENTS_ACCEPTED_HIGH)))||surface.view;
    return !(k&SURFACE_CLASS_PROPOSED)?k:open?k&~SURFACE_CLASS_PROPOSED:SURFACE_CLASS_NONE;
}
#include "relief_render.inc"
/* Metal, edge and dome need the world's position, so the frame's haze profile.
 * Metal also needs the texture's lit texels: the bloom mask, whichever way
 * bloom is set, on a texture unit of its own. A texture that emits as a whole
 * has no unlit texel and gains nothing. */
static int surface_lit_draw(const gp_render_material *m,const image *im,int k,unsigned key){
    if(!haze.active||!m->depth_test)return 0;
    if(k==SURFACE_CLASS_DOME&&(key&SURFACE_DOME)){
        if(surface.variant->phase!=surface.phase){gl_Uniform1f(surface.variant->phase_uniform,surface.phase);surface.variant->phase=surface.phase;}
        return DRAW_DOME;
    }
    if(k!=SURFACE_CLASS_METAL||!(key&(SURFACE_METAL|SURFACE_EDGE))||m->surface_decal||!m->depth_write)return 0;
    if(im->emission_gain>0&&!im->emission_mask)return 0;
    const GLuint mask=im->emission_gain>0?im->emission_mask:0;
    if(mask){
        gl_ActiveTexture(GL_TEXTURE0+SURFACE_LIT_UNIT);gl_BindTexture(GL_TEXTURE_2D,mask);
        gl_ActiveTexture(GL_TEXTURE0);
    }
    if(surface.variant->lit!=(mask!=0)){surface.variant->lit=mask!=0;gl_Uniform1i(surface.variant->lit_uniform,surface.variant->lit);}
    return DRAW_METAL;
}
/* The finished world's depth for the smoke, copied once a frame before the
 * first smoke sprite. Blended world draws are held back until the opaque world
 * is complete (world_effects.inc), so no later draw changes it. A copy, because
 * the sprites are still depth-tested against the scene's own depth and a
 * texture must not be read while it is attached. With MSAA the copy is the
 * resolve that the cast light pass makes too, and each sample keeps its own
 * depth test. When the driver cannot make it, the element is off and the log
 * says why.
 * Only the rectangle that the frame's smoke covers is copied (22 December
 * 2026): the held-back draws are known before the first of them is drawn. A
 * smoke draw outside that queue has the whole target copied. */
typedef struct { int x0,y0,x1,y1; } pixel_box;
static struct { GLuint depth,fbo; int width,height,failed,queued; uint64_t frame,copies; pixel_box need,have; } soft_smoke;
static void soft_smoke_close(void){
    if(gl_DeleteTextures&&soft_smoke.depth)gl_DeleteTextures(1,&soft_smoke.depth);
    if(gl_DeleteFramebuffers&&soft_smoke.fbo)gl_DeleteFramebuffers(1,&soft_smoke.fbo);
    memset(&soft_smoke,0,sizeof soft_smoke);
}
static int smoke_depth(void){
    if(soft_smoke.failed)return 0;
    const uint64_t frame=r.info.submitted_frames+1;
    const int w=r.info.drawable_width,h=r.info.drawable_height;
    const pixel_box need=soft_smoke.queued?soft_smoke.need:(pixel_box){0,0,w,h},have=soft_smoke.have;
    if(soft_smoke.frame==frame&&need.x0>=have.x0&&need.y0>=have.y0&&need.x1<=have.x1&&need.y1<=have.y1)return 1;
    target *scene=r.info.samples?&r.multisample:&r.resolved;
    int ok=1;
    if(!soft_smoke.fbo||soft_smoke.width!=w||soft_smoke.height!=h){
        const int queued=soft_smoke.queued;
        soft_smoke_close();soft_smoke.queued=queued;soft_smoke.need=need;
        ok=new_texture_name(&soft_smoke.depth,"smoke depth");
        if(ok){
            /* shutter_texture binds the new texture to the active unit. */
            gl_ActiveTexture(GL_TEXTURE0+SURFACE_DEPTH_UNIT);
            shutter_texture(soft_smoke.depth,GL_DEPTH24_STENCIL8,w,h);
            gl_GenFramebuffers(1,&soft_smoke.fbo);gl_BindFramebuffer(GL_FRAMEBUFFER,soft_smoke.fbo);
            gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_TEXTURE_2D,soft_smoke.depth,0);
            const GLenum none=GL_NONE;gl_DrawBuffers(1,&none);gl_ReadBuffer(GL_NONE);
            if(gl_CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)ok=fail("the depth copy's framebuffer is incomplete");
            soft_smoke.width=w;soft_smoke.height=h;
        }
    }
    if(ok){
        gl_DepthMask(GL_TRUE);
        gl_BindFramebuffer(GL_READ_FRAMEBUFFER,scene->framebuffer);gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,soft_smoke.fbo);
        if(need.x1>need.x0&&need.y1>need.y0)gl_BlitFramebuffer(need.x0,need.y0,need.x1,need.y1,need.x0,need.y0,need.x1,need.y1,GL_DEPTH_BUFFER_BIT,GL_NEAREST);
        gl_DepthMask(GL_FALSE);   /* as the sprite's own state, already applied */
        if(!soft_smoke.copies)ok=check_gl_now("smoke depth copy");
    }
    gl_BindFramebuffer(GL_FRAMEBUFFER,scene->framebuffer);
    gl_ActiveTexture(GL_TEXTURE0+SURFACE_DEPTH_UNIT);gl_BindTexture(GL_TEXTURE_2D,ok?soft_smoke.depth:0);gl_ActiveTexture(GL_TEXTURE0);
    if(!ok){
        fprintf(stderr,"[effects] The smoke element is off (%d samples): %s\n",(int)r.info.samples,r.error[0]?r.error:"no readable depth");
        soft_smoke_close();soft_smoke.failed=1;r.error[0]=0;while(gl_GetError()!=GL_NO_ERROR){}
        return 0;
    }
    if(!soft_smoke.copies++)fprintf(stderr,"[effects] Smoke edges: depth copy %dx%d samples=%d\n",w,h,(int)r.info.samples);
    soft_smoke.frame=frame;soft_smoke.have=need;return 1;
}
/* The 26 smoke and steam images that engine_texture.c recognises, drawn as
 * blended, depth-tested world sprites. Fire, sparks and tracers never carry
 * the mark. */
static int surface_smoke_kind(const gp_render_material *m,const image *im){
    if(!im->diffuse_smoke||!haze.active||!m->depth_test||m->depth_write||m->surface_decal)return 0;
    return m->blend==GP_BLEND_ALPHA||m->blend==GP_BLEND_ALPHA_ONE?DRAW_SMOKE:m->blend==GP_BLEND_ONE_ONE?DRAW_SMOKE_ADDED:0;
}
static int surface_smoke_flag(const gp_render_material *m,uint32_t texture){
    return !bloom.ui&&m->hud_width<=0&&texture?surface_smoke_kind(m,&r.textures[texture&65535]):0;
}
/* Before a draw's state is written: the smoke program for a smoke sprite, the
 * world's for everything else. 1 when it changed: the draw writes all its state. */
static int surface_smoke_program(const gp_render_material *m,uint32_t texture){
    if(!surface.soft_live)return 0;
    /* A draw that writes depth after the copy makes it stale. */
    if(m->depth_write)soft_smoke.frame=0;
    const int on=surface_smoke_flag(m,texture)&&smoke_depth();
    if(on==surface.soft_on)return 0;
    if(!on){surface_world_program();gl_UseProgram(r.program);return 1;}
    surface_program(surface.soft->program,&surface.soft->loc);surface.soft_on=1;
    gl_UseProgram(r.program);
    /* What the world's program was given once for this world pass. */
    if(!haze.soft_set||haze.soft_program!=r.program){
        haze.soft_program=r.program;haze.soft_set=1;
        gl_Uniform2f(r.size_uniform,(float)r.info.logical_width,(float)r.info.logical_height);haze_uniforms(r.program);
    }
    return 1;
}
/* The held-back world draws (world_effects.inc) name their smoke before any of
 * them is drawn, one call a draw, between begin and end. */
static void surface_smoke_queue_begin(void){
    soft_smoke.queued=surface.soft_live;
    soft_smoke.need=(pixel_box){INT_MAX,INT_MAX,INT_MIN,INT_MIN};
}
static void surface_smoke_queue_add(const gp_render_material *m,uint32_t texture,const gp_render_vertex *v,size_t n){
    if(!soft_smoke.queued||!texture||!n||!surface_smoke_kind(m,&r.textures[texture&65535]))return;
    float low[2]={v->x,v->y},high[2]={v->x,v->y};
    for(size_t i=1;i<n;i++){
        low[0]=fminf(low[0],v[i].x);high[0]=fmaxf(high[0],v[i].x);
        low[1]=fminf(low[1],v[i].y);high[1]=fmaxf(high[1],v[i].y);
    }
    const int w=r.info.drawable_width,h=r.info.drawable_height;
    const float sx=(float)r.info.width/r.info.logical_width,sy=(float)r.info.height/r.info.logical_height;
    /* One pixel more on every side; the engine's Y runs down. */
    const pixel_box b={(int)fmaxf(0,floorf(r.info.x+fmaxf(low[0],-1e6f)*sx)-1),(int)fmaxf(0,floorf(h-r.info.y-fminf(high[1],1e6f)*sy)-1),
        (int)fminf((float)w,ceilf(r.info.x+fminf(high[0],1e6f)*sx)+1),(int)fminf((float)h,ceilf(h-r.info.y-fmaxf(low[1],-1e6f)*sy)+1)};
    if(b.x1<=b.x0||b.y1<=b.y0)return;
    pixel_box *a=&soft_smoke.need;
    if(b.x0<a->x0)a->x0=b.x0;
    if(b.y0<a->y0)a->y0=b.y0;
    if(b.x1>a->x1)a->x1=b.x1;
    if(b.y1>a->y1)a->y1=b.y1;
}
static void surface_smoke_queue_end(void){
    soft_smoke.queued=0;
    if(surface.soft_on){surface_world_program();gl_UseProgram(r.program);}
}
/* The class of a draw. Outside the world (the frontend, and from
 * bloom_begin_mode(1) on, the cockpit and HUD) it is -1: no element applies,
 * as for class 0, and the views leave those pixels alone. */
static void surface_draw_state(const gp_render_material *m,uint32_t texture){
    if(surface.soft_on){
        const int flag=surface_smoke_flag(m,texture);
        if(flag!=surface.written){gl_Uniform1i(surface.class_uniform,flag);surface.written=flag;}
        return;
    }
    if(!surface.active||surface.class_uniform<0)return;
    if(surface.relief){surface_relief_draw(m,texture);return;}
    const unsigned key=surface.variant->key;
    if(!(key&SURFACE_GENERAL)){
        int flags=0;
        if(!bloom.ui&&m->hud_width<=0&&texture){
            const image *im=&r.textures[texture&65535];const int k=surface_class_of(im);
            if((key&SURFACE_HOLD)&&!m->flat_shading&&r.options.filter!=GP_RENDER_BILINEAR&&k>=SURFACE_CLASS_MATTE&&k<=SURFACE_CLASS_PANES)flags=DRAW_HOLD;
            if(key&(SURFACE_METAL|SURFACE_EDGE|SURFACE_DOME))flags|=surface_lit_draw(m,im,k,key);
        }
        if(flags!=surface.written){gl_Uniform1i(surface.class_uniform,flags);surface.written=flags;}
        return;
    }
    if(surface.elements&SURFACE_HOLD){
        const int stepped=r.options.filter!=GP_RENDER_BILINEAR;
        if(stepped!=surface.stepped){gl_Uniform1i(surface.variant->stepped_uniform,stepped);surface.stepped=stepped;}
    }
    int k=-1;
    if(!bloom.ui&&m->hud_width<=0)k=texture?surface_class_of(&r.textures[texture&65535]):SURFACE_CLASS_NONE;
    if(k!=surface.written){gl_Uniform1i(surface.class_uniform,k);surface.written=k;}
    /* Layer views count fragments: every one adds, whatever its material. */
    if((surface.view==SURFACE_VIEW_LAYERS||surface.view==SURFACE_VIEW_LAYERS2)){gl_Enable(GL_BLEND);gl_BlendFunc(GL_ONE,GL_ONE);}
}
/* The layer views count over black. */
static void surface_clear_colour(gp_render_phase phase){
    if(surface.active&&(surface.view==SURFACE_VIEW_LAYERS||surface.view==SURFACE_VIEW_LAYERS2)&&phase==GP_RENDER_GAME)memset(r.clear_rgb,0,sizeof r.clear_rgb);
}
int gp_render_texture_surface(uint32_t handle,int surface_class){
    if(legacy_mode)return 1;
    if(!owner())return 0;
    const int k=surface_class&~SURFACE_CLASS_PROPOSED;
    if(!texture_object(handle)||k<0||k>=SURFACE_CLASS_COUNT)return fail("Invalid surface class");
    /* A new registration: no queued draw uses this handle yet. */
    r.textures[handle&65535].surface_class=surface_class;
    return 1;
}
/* A GroundDetail composite takes the class of the textures it is built
 * from, or 0 when they disagree. */
static void surface_composite(uint32_t composite,const uint32_t source[4]){
    int k=r.textures[source[0]&65535].surface_class;
    for(int i=1;i<4;i++)if(r.textures[source[i]&65535].surface_class!=k){
        fprintf(stderr,"[effects] Ground composite %08x: its sources have different surface classes; class 0\n",composite);k=0;break;
    }
    r.textures[composite&65535].surface_class=k;
}

/* A presentation may contain a standalone clear and a separate world.
 * Time each scene through its world end, excluding the HUD and the gap
 * between scenes. Publish their sum once, tagged at issue. The context
 * owner collects old queries without making the game thread wait. */
enum { TIMER_QUERIES=32, TIMER_RESULTS=64 };
typedef struct { uint64_t frame; int state; } timer_issue;
typedef struct { timer_issue issue; uint64_t ns; } timer_result;
static struct {
    int on,world_open,open;
    GLuint query[TIMER_QUERIES];
    unsigned head,tail;
    void (APIENTRY *GenQueries)(GLsizei,GLuint *);
    void (APIENTRY *DeleteQueries)(GLsizei,const GLuint *);
    void (APIENTRY *BeginQuery)(GLenum,GLuint);
    void (APIENTRY *EndQuery)(GLenum);
    void (APIENTRY *GetQueryObjectiv)(GLuint,GLenum,GLint *);
    void (APIENTRY *GetQueryObjectui64v)(GLuint,GLenum,GLuint64 *);
    timer_issue issue[TIMER_QUERIES];
    uint64_t total_ns, skipped_frame;
    unsigned skipped, overflow;
    /* One context owner writes results. The benchmark consumes them
     * in order, including when several are ready at the same begin. */
    timer_result results[TIMER_RESULTS], last;
    _Atomic unsigned produced, consumed;
} timer;
static void timer_open(int version){
    const char *option=getenv("GP_SURFACE_TIMERS");
    if(!option||!*option||!strcmp(option,"0")||!strcmp(option,"off"))return;
    if(strcmp(option,"1")){fprintf(stderr,"[surface-timers] GP_SURFACE_TIMERS accepts 0 or 1; ignoring \"%s\"\n",option);return;}
    if(version>=33||extension("GL_ARB_timer_query")){
        *(void **)(&timer.GenQueries)=SDL_GL_GetProcAddress("glGenQueries");
        *(void **)(&timer.DeleteQueries)=SDL_GL_GetProcAddress("glDeleteQueries");
        *(void **)(&timer.BeginQuery)=SDL_GL_GetProcAddress("glBeginQuery");
        *(void **)(&timer.EndQuery)=SDL_GL_GetProcAddress("glEndQuery");
        *(void **)(&timer.GetQueryObjectiv)=SDL_GL_GetProcAddress("glGetQueryObjectiv");
        *(void **)(&timer.GetQueryObjectui64v)=SDL_GL_GetProcAddress("glGetQueryObjectui64v");
    }
    if(!timer.GenQueries||!timer.DeleteQueries||!timer.BeginQuery||!timer.EndQuery||!timer.GetQueryObjectiv||!timer.GetQueryObjectui64v){
        fprintf(stderr,"[surface-timers] off: OpenGL %d.%d offers no timer queries (GL_ARB_timer_query)\n",version/10,version%10);
        memset(&timer,0,sizeof timer);return;
    }
    timer.GenQueries(TIMER_QUERIES,timer.query);
    timer.on=1;
    fprintf(stderr,"[surface-timers] on: the world's drawing is timed on the GPU each game frame (frame log column world_gpu_ms)\n");
}
/* Render thread, or the game thread without it. */
static void timer_publish(timer_issue issue){
    unsigned n=atomic_load(&timer.produced);
    if(n-atomic_load(&timer.consumed)>=TIMER_RESULTS){timer.overflow++;return;}
    timer.results[n%TIMER_RESULTS]=(timer_result){issue,timer.total_ns};
    atomic_store(&timer.produced,n+1);
}
static void exec_timer_begin(void *argument){
    const timer_issue now=*(const timer_issue *)argument;
    while(timer.tail!=timer.head){
        unsigned slot=timer.tail%TIMER_QUERIES;
        timer_issue issue=timer.issue[slot];
        /* Only the next presentation proves that this one has ended. */
        if(issue.frame==now.frame)break;
        GLuint q=timer.query[slot];GLint available=0;
        timer.GetQueryObjectiv(q,GL_QUERY_RESULT_AVAILABLE,&available);
        if(!available)break;
        GLuint64 ns=0;timer.GetQueryObjectui64v(q,GL_QUERY_RESULT,&ns);
        timer.total_ns+=ns;
        timer.tail++;
        if(timer.tail==timer.head||timer.issue[timer.tail%TIMER_QUERIES].frame!=issue.frame){
            if(issue.state>=0)timer_publish(issue);
            timer.total_ns=0;
        }
    }
    if(timer.skipped_frame==now.frame)return;
    if(timer.head-timer.tail==TIMER_QUERIES){
        /* Never report a partial frame if the GPU falls behind. Earlier
         * passes of this presentation are still queued at this point. */
        timer_issue *last=&timer.issue[(timer.head-1)%TIMER_QUERIES];
        if(last->frame==now.frame)last->state=-1;
        timer.skipped_frame=now.frame;timer.skipped++;
        return;
    }
    timer.issue[timer.head%TIMER_QUERIES]=now;
    timer.BeginQuery(GL_TIME_ELAPSED,timer.query[timer.head%TIMER_QUERIES]);
    timer.open=1;
}
static void exec_timer_end(void *unused){
    (void)unused;
    if(!timer.open)return;
    timer.EndQuery(GL_TIME_ELAPSED);timer.head++;timer.open=0;
}
static void timer_call(void (*fn)(void *)){
    timer_issue issue={surface.frames,surface.state};
    if(queue_active()){
        timer_issue *argument=q_alloc(fn,sizeof issue,0,NULL);
        *argument=issue;q_commit();
    }else fn(&issue);
}
static void timer_world_begin(gp_render_phase phase){
    if(!timer.on||phase!=GP_RENDER_GAME)return;
    timer_call(exec_timer_begin);timer.world_open=1;
}
static int timer_world_end(void){
    if(!timer.world_open)return 1;
    if(!flush_draws())return 0;
    timer_call(exec_timer_end);timer.world_open=0;
    return 1;
}
/* After the render thread has stopped, with the context on the game thread. */
static void timer_close(void){
    if(timer.skipped||timer.overflow)
        fprintf(stderr,"[surface-timers] skipped %u presentations, result queue overflow %u\n",timer.skipped,timer.overflow);
    if(timer.on&&timer.DeleteQueries){if(timer.open)timer.EndQuery(GL_TIME_ELAPSED);timer.DeleteQueries(TIMER_QUERIES,timer.query);}
    memset(&timer,0,sizeof timer);
}
int gp_render_world_gpu_ms(double *ms){
    if(!timer.on)return -1;
    unsigned n=atomic_load(&timer.consumed);
    if(n==atomic_load(&timer.produced))return 0;
    timer.last=timer.results[n%TIMER_RESULTS];
    atomic_store(&timer.consumed,n+1);
    *ms=(double)timer.last.ns/1e6;
    return 1;
}
int gp_render_world_gpu_state(void){return surface.alternate?timer.last.issue.state:-1;}
uint64_t gp_render_world_gpu_frame(void){return timer.last.issue.frame;}
