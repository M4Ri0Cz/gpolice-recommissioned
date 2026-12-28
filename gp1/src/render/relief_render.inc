/* A guarded map upload. The renderer owns the texture. The native GL queue
 * copies the image, so the temporary coverage can be released immediately. */
unsigned gp_render_surface_generation(void) { return surface_generation; }
int gp_render_surface_relief(void) { return surface.active ? surface.relief : 0; }
void gp_render_surface_mask(const uint8_t *pixels,int width,int height,int x,int z,int pitch) {
    surface.mask_valid=0;
    if(!pixels||legacy_mode||!surface.active||!(surface.relief&2))return;
    GLint limit=0;
    gl_GetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
    if(width>limit||height>limit||!width||!height||!pitch){
        fprintf(stderr,"[surface] Ground shadow map exceeds texture limits, retaining Middle\n");
        return;
    }
    if(!surface.mask)gl_GenTextures(1,&surface.mask);
    if(!surface.mask)return;
    gl_ActiveTexture(GL_TEXTURE0+7);
    gl_BindTexture(GL_TEXTURE_2D,surface.mask);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    gl_TexImage2D(GL_TEXTURE_2D,0,GL_R8,width,height,0,GL_RED,GL_UNSIGNED_BYTE,pixels);
    gl_GenerateMipmap(GL_TEXTURE_2D);
    gl_ActiveTexture(GL_TEXTURE0);
    if(gl_GetError()!=GL_NO_ERROR){
        fprintf(stderr,"[surface] Ground coverage unavailable, retaining Middle\n");
        return;
    }
    surface.mask_x=x; surface.mask_z=z;
    surface.mask_s=1.f/(width*pitch); surface.mask_t=1.f/(height*pitch);
    surface.mask_valid=1; surface.mask_frame=UINT64_MAX;
}
static void surface_relief_draw(const gp_render_material *m,uint32_t texture) {
    int flags=0;
    if(!bloom.ui&&m->hud_width<=0&&texture&&!m->flat_shading){
        const int k=surface_class_of(&r.textures[texture&65535]);
        if((surface.elements&SURFACE_HOLD)&&r.options.filter!=GP_RENDER_BILINEAR&&k>=1&&k<=3)
            flags|=1;
        if(m->lamp_surface==1&&surface.mask_valid&&haze.active&&(surface.relief&2)){
            flags|=2;
            if(surface.mask_frame!=surface.frames){
                gl_ActiveTexture(GL_TEXTURE0+7);
                gl_BindTexture(GL_TEXTURE_2D,surface.mask);
                gl_ActiveTexture(GL_TEXTURE0);
                gl_Uniform4f(surface.variant->mask_coords,haze.frame.camera_x-surface.mask_x,
                             haze.frame.camera_z-surface.mask_z,surface.mask_s,surface.mask_t);
                surface.mask_frame=surface.frames;
            }
        }
        if(m->lamp_surface==2&&(surface.relief&1)&&(k==SURFACE_CLASS_MATTE||k==SURFACE_CLASS_PANES))flags|=4;
    }
    if(surface.written!=flags){
        gl_Uniform1i(surface.class_uniform,flags);
        surface.written=flags;
    }
}
