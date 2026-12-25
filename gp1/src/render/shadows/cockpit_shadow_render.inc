/* Included by native_render.c: cockpit shadows (docs/SHADOWS.md#cockpit-shadows).
 * Draws the stencil runs that cockpit_shadows.c prepares, then darkens every
 * marked pixel once. One stencil bit is used: 0x80 in the modern renderer's
 * depth24-stencil8 scene, the top bit of the legacy window's stencil buffer.
 * Faces replay through the same vertex arithmetic as the cockpit's own draw
 * (the modern program's invariant position, legacy_draw's Vertex4f), so a
 * face clears exactly the pixels it painted. Only the colour target is
 * darkened, never the bloom emission target, as in the world composite. */
#include "shadows/cockpit_shadows.h"
static struct {
    GLuint program;GLint size,cutout,masked,shade;
    int unavailable_logged;
    gp_render_vertex *staging;size_t capacity;
} cockpit;
static void cockpit_close(void){
    if(cockpit.program&&gl_DeleteProgram)gl_DeleteProgram(cockpit.program);
    free(cockpit.staging);memset(&cockpit,0,sizeof cockpit);
}
/* The modern scene always has eight stencil bits. The legacy window has a
 * stencil buffer only when one was requested before the window was created
 * (gp_render_legacy_stencil_configure) and the driver supplied it. */
int gp_render_cockpit_shadows_available(void){
    if(!r.context)return 0;
    if(!legacy_mode)return 1;
    if(legacy_stencil_bits>0)return 1;
    if(!cockpit.unavailable_logged){
        fprintf(stderr,"[shadows] cockpit shadows unavailable: the legacy window has no stencil buffer%s; world shadows unchanged\n",
            legacy_stencil_requested||legacy_effects?" (the driver supplied none)":" (Shadows was below Medium at launch; restart to add one)");
        cockpit.unavailable_logged=1;
    }
    return 0;
}
static int cockpit_open(void){
    if(cockpit.program)return 1;
    const char *vertex="#version 130\ninvariant gl_Position;in vec4 position;in vec2 uv;uniform vec2 logical_size;out vec2 texcoord;"
        "void main(){float w=1.0/position.w;vec2 ndc=vec2(position.x/logical_size.x*2.0-1.0,1.0-position.y/logical_size.y*2.0);"
        "gl_Position=vec4(ndc*w,(position.z*2.0-1.0)*w,w);texcoord=uv;}";
    const char *fragment="#version 130\nin vec2 texcoord;uniform sampler2D image;uniform sampler2D lit;uniform int cutout;uniform int masked;"
        "uniform vec4 shade;out vec4 output_colour;void main(){if(cutout!=0&&texture(image,texcoord).a<0.5)discard;"
        "if(masked!=0&&texture(lit,texcoord).r>=0.5)discard;output_colour=shade;}";
    GLuint vs=shader(GL_VERTEX_SHADER,vertex),fs=shader(GL_FRAGMENT_SHADER,fragment);
    if(!vs||!fs){if(vs)gl_DeleteShader(vs);if(fs)gl_DeleteShader(fs);return 0;}
    GLuint p=gl_CreateProgram();gl_AttachShader(p,vs);gl_AttachShader(p,fs);link_program(p);
    gl_DeleteShader(vs);gl_DeleteShader(fs);GLint ok=0;gl_GetProgramiv(p,GL_LINK_STATUS,&ok);
    if(!ok){char log[1024];gl_GetProgramInfoLog(p,sizeof log,NULL,log);gl_DeleteProgram(p);return fail("Cockpit shadow link: %s",log);}
    cockpit.program=p;cockpit.size=gl_GetUniformLocation(p,"logical_size");cockpit.cutout=gl_GetUniformLocation(p,"cutout");
    cockpit.masked=gl_GetUniformLocation(p,"masked");cockpit.shade=gl_GetUniformLocation(p,"shade");
    gl_UseProgram(p);gl_Uniform1i(gl_GetUniformLocation(p,"image"),0);gl_Uniform1i(gl_GetUniformLocation(p,"lit"),1);
    return check_gl("cockpit shadow program");
}
/* The darkening rectangle: the shade's pieces, widened to whole pixels. */
static void cockpit_quad(gp_render_vertex q[6],const float b[4],unsigned opacity){
    const float lw=(float)r.info.logical_width,lh=(float)r.info.logical_height;
    const float x0=fmaxf(0,floorf(b[0])-1),y0=fmaxf(0,floorf(b[1])-1),x1=fminf(lw,ceilf(b[2])+1),y1=fminf(lh,ceilf(b[3])+1);
    const gp_render_vertex c[4]={{x0,y0,0,1,0,0,{0,0,0,(uint8_t)opacity}},{x1,y0,0,1,0,0,{0,0,0,(uint8_t)opacity}},
        {x1,y1,0,1,0,0,{0,0,0,(uint8_t)opacity}},{x0,y1,0,1,0,0,{0,0,0,(uint8_t)opacity}}};
    q[0]=c[0];q[1]=c[1];q[2]=c[2];q[3]=c[0];q[4]=c[2];q[5]=c[3];
}
static GLuint cockpit_lit_mask(uint32_t texture){return texture&&texture_object(texture)?r.textures[texture&65535].lit_mask:0;}
static int legacy_cockpit_shadows(const gp_render_vertex *,size_t,const gp_cockpit_shadow_draw *,size_t,
    const gp_cockpit_shadow_run *,size_t,const gp_cockpit_shadow_shade *,size_t);
int gp_render_cockpit_shadows(const gp_render_vertex *v,size_t nv,const gp_cockpit_shadow_draw *draws,size_t nd,
    const gp_cockpit_shadow_run *runs,size_t nr,const gp_cockpit_shadow_shade *shades,size_t ns){
    if(!ns)return 1;
    if(!owner()||!r.frame_open||!v||!draws||!runs||!shades)return fail("Invalid cockpit shadow submission");
    size_t used_runs=0,used_draws=0;
    for(size_t i=0;i<ns;i++){if(shades[i].opacity>255||shades[i].runs>nr-used_runs)return fail("Invalid cockpit shadow submission");used_runs+=shades[i].runs;}
    for(size_t i=0;i<used_runs;i++){
        if(runs[i].clears>nd-used_draws||runs[i].marks>nd-used_draws-runs[i].clears)return fail("Invalid cockpit shadow submission");
        used_draws+=runs[i].clears+runs[i].marks;
    }
    for(size_t i=0;i<used_draws;i++)if(draws[i].first>nv||draws[i].count>nv-draws[i].first||draws[i].count%3)return fail("Invalid cockpit shadow submission");
    if(!gp_render_cockpit_shadows_available())return 1;
    if(!flush_draws())return 0;
    if(legacy_mode)return legacy_cockpit_shadows(v,nv,draws,nd,runs,nr,shades,ns);
    if(!cockpit_open())return 0;
    /* One upload: every face and piece, then each shade's rectangle. */
    if(nv>SIZE_MAX/sizeof *v-6*ns)return fail("Cockpit shadow upload too large");
    size_t total=nv+6*ns;
    if(total>cockpit.capacity){
        gp_render_vertex *p=realloc(cockpit.staging,total*sizeof *p);if(!p)return fail("Cockpit shadow allocation failed");
        cockpit.staging=p;cockpit.capacity=total;
    }
    memcpy(cockpit.staging,v,nv*sizeof *v);
    for(size_t i=0;i<ns;i++)cockpit_quad(cockpit.staging+nv+6*i,shades[i].bounds,shades[i].opacity);
    const uint32_t none=0;
    if(!upload_geometry(cockpit.staging,total,&none,0,0))return 0;
    gl_UseProgram(cockpit.program);gl_Uniform2f(cockpit.size,r.info.logical_width,r.info.logical_height);
    const GLenum colour=GL_COLOR_ATTACHMENT0;gl_DrawBuffers(1,&colour);
    gl_Disable(GL_DEPTH_TEST);gl_DepthMask(GL_FALSE);gl_Disable(GL_BLEND);gl_Disable(GL_POLYGON_OFFSET_FILL);gl_Disable(GL_CULL_FACE);
    gl_Disable(GL_SCISSOR_TEST);gl_Enable(GL_STENCIL_TEST);gl_StencilMask(0x80);gl_ClearStencil(0);gl_Clear(GL_STENCIL_BUFFER_BIT);
    gl_ColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
    gl_StencilOpSeparate(GL_FRONT_AND_BACK,GL_KEEP,GL_KEEP,GL_REPLACE);
    gl_Uniform4f(cockpit.shade,0,0,0,0);
    int cutout=-1,masked=-1;GLuint bound_image=0,bound_lit=0;
    size_t d=0,run=0;
    for(size_t i=0;i<ns;i++){
        for(uint32_t k=0;k<shades[i].runs;k++,run++){
            for(unsigned phase=0;phase<2;phase++){
                gl_StencilFunc(GL_ALWAYS,phase?0x80:0,0x80);
                const uint32_t n=phase?runs[run].marks:runs[run].clears;
                for(uint32_t j=0;j<n;j++,d++){
                    const gp_cockpit_shadow_draw *e=&draws[d];
                    GLuint picture=e->texture?texture_object(e->texture):r.white,lit=e->lit?cockpit_lit_mask(e->texture):0;
                    if(!picture)return fail("Cockpit shadow texture became unavailable");
                    const int want_cutout=e->cutout,want_masked=lit!=0;
                    if(picture!=bound_image){gl_ActiveTexture(GL_TEXTURE0);gl_BindTexture(GL_TEXTURE_2D,picture);bound_image=picture;}
                    if(lit&&lit!=bound_lit){gl_ActiveTexture(GL_TEXTURE1);gl_BindTexture(GL_TEXTURE_2D,lit);gl_ActiveTexture(GL_TEXTURE0);bound_lit=lit;}
                    if(want_cutout!=cutout){gl_Uniform1i(cockpit.cutout,want_cutout);cutout=want_cutout;}
                    if(want_masked!=masked){gl_Uniform1i(cockpit.masked,want_masked);masked=want_masked;}
                    gl_DrawArrays(GL_TRIANGLES,(GLint)e->first,(GLsizei)e->count);r.info.draw_calls++;
                }
            }
        }
        /* Darken each marked pixel once and clear its bit. */
        gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);gl_Enable(GL_BLEND);gl_BlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        gl_StencilFunc(GL_EQUAL,0x80,0x80);gl_StencilOpSeparate(GL_FRONT_AND_BACK,GL_KEEP,GL_KEEP,GL_ZERO);
        if(cutout){gl_Uniform1i(cockpit.cutout,0);cutout=0;}
        if(masked){gl_Uniform1i(cockpit.masked,0);masked=0;}
        gl_Uniform4f(cockpit.shade,0,0,0,shades[i].opacity/255.f);
        gl_DrawArrays(GL_TRIANGLES,(GLint)(nv+6*i),6);r.info.draw_calls++;
        gl_Uniform4f(cockpit.shade,0,0,0,0);
        gl_ColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);gl_Disable(GL_BLEND);
        gl_StencilOpSeparate(GL_FRONT_AND_BACK,GL_KEEP,GL_KEEP,GL_REPLACE);
    }
    /* The next ordinary draw reapplies its whole material (flush_stream). */
    gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);gl_Disable(GL_STENCIL_TEST);gl_StencilMask(0xff);
    gl_ActiveTexture(GL_TEXTURE0);gl_UseProgram(r.program);
    return check_gl("cockpit shadows");
}
/* Legacy: fixed function, one texture unit. A lit draw uses the image's
 * lit mask alone; no reviewed lit image is colour keyed. */
static void legacy_cockpit_vertices(const gp_render_vertex *v,size_t n,const float *us,const float *vs){
    if(!legacy_array)legacy_Begin(GL_TRIANGLES);
    for(size_t i=0;i<n;i++){
        const gp_render_vertex *p=&v[i];float w=1/p->reciprocal_w;
        const float u=us?p->u**us:0,t=vs?p->v**vs:0;
        if(legacy_array){
            const size_t slot=i%LEGACY_ARRAY_VERTICES;legacy_array_vertex *a=&legacy_array[slot];
            a->uv[0]=u;a->uv[1]=t;a->uv[2]=0;a->uv[3]=1;
            a->position[0]=(p->x/r.info.logical_width*2-1)*w;
            a->position[1]=(1-p->y/r.info.logical_height*2)*w;
            a->position[2]=(p->depth*2-1)*w;a->position[3]=w;
            memcpy(a->colour,p->rgba,4);
            if(slot+1==LEGACY_ARRAY_VERTICES||i+1==n){
                legacy_DrawRangeElements(GL_TRIANGLES,0,(GLuint)slot,(GLsizei)(slot+1),GL_UNSIGNED_SHORT,legacy_indices);
                r.info.draw_calls++;
            }
        }else{
            legacy_Color4ubv(p->rgba);legacy_TexCoord4f(u,t,0,1);
            legacy_Vertex4f((p->x/r.info.logical_width*2-1)*w,(1-p->y/r.info.logical_height*2)*w,(p->depth*2-1)*w,w);
        }
    }
    if(!legacy_array){legacy_End();r.info.draw_calls++;}
}
static int legacy_cockpit_shadows(const gp_render_vertex *v,size_t nv,const gp_cockpit_shadow_draw *draws,size_t nd,
    const gp_cockpit_shadow_run *runs,size_t nr,const gp_cockpit_shadow_shade *shades,size_t ns){
    (void)nv;(void)nd;(void)nr;
    const GLuint bit=1u<<((legacy_stencil_bits>8?8:legacy_stencil_bits)-1);
    if(legacy_scene_bound)legacy_use(0);
    GLint scissor=0;gl_GetIntegerv(GL_SCISSOR_TEST,&scissor);
    gl_Disable(GL_DEPTH_TEST);gl_DepthMask(GL_FALSE);gl_Disable(GL_BLEND);gl_Disable(GL_FOG);gl_Disable(GL_POLYGON_OFFSET_FILL);
    gl_Disable(GL_ALPHA_TEST);gl_Disable(GL_SCISSOR_TEST);
    gl_Enable(GL_STENCIL_TEST);gl_StencilMask(bit);gl_ClearStencil(0);gl_Clear(GL_STENCIL_BUFFER_BIT);
    gl_ColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);legacy_StencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);
    legacy_TexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_REPLACE);
    size_t d=0,run=0;
    for(size_t i=0;i<ns;i++){
        for(uint32_t k=0;k<shades[i].runs;k++,run++){
            for(unsigned phase=0;phase<2;phase++){
                gl_StencilFunc(GL_ALWAYS,phase?(GLint)bit:0,bit);
                const uint32_t n=phase?runs[run].marks:runs[run].clears;
                for(uint32_t j=0;j<n;j++,d++){
                    const gp_cockpit_shadow_draw *e=&draws[d];
                    const GLuint lit=e->lit?cockpit_lit_mask(e->texture):0,picture=e->cutout&&!lit?texture_object(e->texture):0;
                    const image *im=e->texture&&texture_object(e->texture)?&r.textures[e->texture&65535]:NULL;
                    if(lit||picture){
                        gl_Enable(GL_TEXTURE_2D);gl_BindTexture(GL_TEXTURE_2D,lit?lit:picture);
                        legacy_AlphaFunc(lit?GL_LESS:GL_GEQUAL,.5f);gl_Enable(GL_ALPHA_TEST);
                        legacy_cockpit_vertices(v+e->first,e->count,&im->legacy_us,&im->legacy_vs);
                        gl_Disable(GL_ALPHA_TEST);
                    }else{gl_Disable(GL_TEXTURE_2D);legacy_cockpit_vertices(v+e->first,e->count,NULL,NULL);}
                }
            }
        }
        gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);gl_Disable(GL_TEXTURE_2D);
        gl_Enable(GL_BLEND);gl_BlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        gl_StencilFunc(GL_EQUAL,(GLint)bit,bit);legacy_StencilOp(GL_KEEP,GL_KEEP,GL_ZERO);
        gp_render_vertex q[6];cockpit_quad(q,shades[i].bounds,shades[i].opacity);
        legacy_cockpit_vertices(q,6,NULL,NULL);
        gl_ColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);gl_Disable(GL_BLEND);legacy_StencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);
    }
    gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);gl_Disable(GL_STENCIL_TEST);gl_StencilMask(0xff);
    legacy_TexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);legacy_AlphaFunc(GL_GEQUAL,.5f);
    if(scissor)gl_Enable(GL_SCISSOR_TEST);
    return check_gl("legacy cockpit shadows");
}
/* A cockpit screen or lamp image's lit texels (cockpit_lit_catalog.h): they
 * never take a cockpit shadow and, in the modern renderer, glow in the
 * interface bloom pass at gain (bloom_mask). mask: one byte per texel. */
int gp_render_texture_cockpit_lit(uint32_t handle,const uint8_t *mask,size_t bytes,float gain){
    if(!owner()||world_effects_uses_texture(handle)||!flush_draws())return 0;
    if(!texture_object(handle)||!mask||!isfinite(gain)||gain<0||gain>1)return fail("Invalid cockpit lit mask");
    image *im=&r.textures[handle&65535];
    if(bytes!=(size_t)im->width*im->height)return fail("Invalid cockpit lit mask dimensions");
    if(!frontend_invalidate())return 0;
    GLuint object=0;
    if(!legacy_mode&&gl_ActiveTexture)gl_ActiveTexture(GL_TEXTURE0);
    if(!new_texture_name(&object,"cockpit mask"))return 0;
    gl_BindTexture(GL_TEXTURE_2D,object);gl_PixelStorei(GL_UNPACK_ALIGNMENT,1);
    if(legacy_mode){
        /* Padded like legacy_texture, so the image's scale applies. */
        int w=1,h=1;while(w<im->width)w*=2;while(h<im->height)h*=2;
        uint8_t *p=malloc((size_t)w*h);if(!p){gl_DeleteTextures(1,&object);return fail("Cockpit lit mask allocation failed");}
        for(int y=0;y<h;y++)for(int x=0;x<w;x++)p[(size_t)y*w+x]=mask[(size_t)(y<im->height?y:im->height-1)*im->width+(x<im->width?x:im->width-1)];
        gl_TexImage2D(GL_TEXTURE_2D,0,GL_ALPHA8,w,h,0,GL_ALPHA,GL_UNSIGNED_BYTE,p);free(p);
    }else gl_TexImage2D(GL_TEXTURE_2D,0,GL_R8,im->width,im->height,0,GL_RED,GL_UNSIGNED_BYTE,mask);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    if(!check_gl("cockpit lit mask")){gl_DeleteTextures(1,&object);return 0;}
    if(im->lit_mask)gl_DeleteTextures(1,&im->lit_mask);
    im->lit_mask=object;if(!legacy_mode)im->ui_emission_gain=gain;
    return 1;
}
int gp_render_texture_has_cockpit_lit(uint32_t handle){return cockpit_lit_mask(handle)!=0;}
