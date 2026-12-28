/* GLSL 1.10 uses the same world-haze model and coverage snapshots as the
 * modern renderer. No FBO, VAO, geometry shader, or depth readback is used. */
static GLuint legacy_haze_program(const char *fragment){
    const char *vertex="#version 110\nvoid main(){gl_Position=gl_Vertex;gl_FrontColor=gl_Color;gl_TexCoord[0]=gl_MultiTexCoord0;}";
    GLuint v=shader(GL_VERTEX_SHADER,vertex),f=shader(GL_FRAGMENT_SHADER,fragment);
    if(!v||!f){if(v)gl_DeleteShader(v);if(f)gl_DeleteShader(f);return 0;}
    GLuint p=gl_CreateProgram();gl_AttachShader(p,v);gl_AttachShader(p,f);gl_LinkProgram(p);gl_DeleteShader(v);gl_DeleteShader(f);
    GLint ok=0;gl_GetProgramiv(p,GL_LINK_STATUS,&ok);
    if(!ok){gl_DeleteProgram(p);fail("Legacy haze program link failed");return 0;}return p;
}
static GLint legacy_hud_locations[3];static float legacy_hud_cache[8];
static int legacy_scene_program(void){
    if(!r.program){
        const char *fs="#version 110\n" GP_HAZE_GLSL
            "uniform sampler2D image;uniform int haze_mode;uniform vec4 fog;"
            "void main(){"
            "vec4 c=texture2DProj(image,gl_TexCoord[0])*gl_Color;"
            "vec2 h=haze_mode!=0?haze_factors(gl_FragCoord.xy,gl_FragCoord.w):vec2(1,0);"
            "vec3 base=mix(fog.rgb,c.rgb,fog.a);gl_FragColor=vec4(base*h.x+(haze_mode==1?haze_added(gl_FragCoord.xy,h.y):vec3(0)),c.a);}";
        r.program=legacy_haze_program(fs);if(!r.program)return 0;
        haze_mode_uniform=gl_GetUniformLocation(r.program,"haze_mode");haze_reveal_uniform=gl_GetUniformLocation(r.program,"haze_reveal");r.fog_uniform=gl_GetUniformLocation(r.program,"fog");
        gl_UseProgram(r.program);legacy_bound_program=r.program;gl_Uniform1i(gl_GetUniformLocation(r.program,"image"),0);
        fprintf(stderr,"[native-render] GLSL 1.10 haze scene program active\n");
    }
    return 1;
}
/* The HD HUD primitive in its own program (hud_shader.h): scene pixels no
 * longer carry its instructions, and it fits 64 native ALU instructions. */
static int legacy_hud_shader(void){
    if(legacy_hud_program)return 1;
    const char *fs="#version 110\n" GP_HUD_GLSL
        "void main(){vec2 p=gl_TexCoord[0].xy/gl_TexCoord[0].w;gl_FragColor=hud_colour(p,gl_Color,hud_edge(p));}";
    legacy_hud_program=legacy_haze_program(fs);if(!legacy_hud_program)return 0;
    legacy_hud_locations[0]=gl_GetUniformLocation(legacy_hud_program,"hud_extent");
    legacy_hud_locations[1]=gl_GetUniformLocation(legacy_hud_program,"hud_aa");
    legacy_hud_locations[2]=gl_GetUniformLocation(legacy_hud_program,"hud_gain");
    legacy_hud_cached=0;fprintf(stderr,"[native-render] GLSL 1.10 HUD program active\n");return 1;
}
static int legacy_use(GLuint program){
    if(legacy_scene_bound&&legacy_bound_program==program)return 1;
    gl_UseProgram(program);legacy_scene_bound=program!=0;legacy_bound_program=program;return 1;
}
static int legacy_haze_set(void){
    if(!legacy_glsl)return fail("Atmospheric haze needs OpenGL 2.0");
    GLint stencil=0;gl_GetIntegerv(GL_STENCIL_BITS,&stencil);
    if(stencil<8)return fail("Atmospheric haze needs an 8-bit stencil window");
    if(!legacy_full_shaders)return fail("Atmospheric haze needs %d native fragment instructions",GP_FULL_SHADER_ALU);
    if(!legacy_scene_program())return 0;
    legacy_use(r.program);haze_uniforms(r.program);return 1;
}
/* Program per draw: the HUD program for analytic HUD primitives, the haze
 * program while world haze is active, otherwise fixed function, whose
 * texture, colour and linear fog equal the haze program with haze_mode 0. */
static int legacy_shader_draw(const gp_render_material *m,float visibility,const uint8_t *fog){
    if(m->hud_width>0&&legacy_glsl&&(legacy_hud||r.program)){
        if(!legacy_hud_shader())return 0;
        legacy_use(legacy_hud_program);
        float v[8]={m->hud_width,m->hud_height};
        gp_hud_antialias(m->hud_axis_x,m->hud_axis_y,-m->hud_axis_y,m->hud_axis_x,r.info.logical_width,r.info.logical_height,r.info.width,r.info.height,v+2);
        gp_hud_gain(hud_intensity,v+4);
        if(!legacy_hud_cached||memcmp(v,legacy_hud_cache,sizeof v)){
            if(!legacy_hud_cached||memcmp(v,legacy_hud_cache,2*sizeof *v))gl_Uniform2f(legacy_hud_locations[0],v[0],v[1]);
            if(!legacy_hud_cached||memcmp(v+2,legacy_hud_cache+2,2*sizeof *v))gl_Uniform2f(legacy_hud_locations[1],v[2],v[3]);
            if(!legacy_hud_cached||memcmp(v+4,legacy_hud_cache+4,4*sizeof *v))gl_Uniform4f(legacy_hud_locations[2],v[4],v[5],v[6],v[7]);
            memcpy(legacy_hud_cache,v,sizeof v);legacy_hud_cached=1;
        }
        return 1;
    }
    if(!r.program||!haze.active){if(legacy_scene_bound)legacy_use(0);return 1;}
    legacy_use(r.program);
    haze_draw_state(m);
    if(!legacy_material_valid || visibility!=legacy_visibility || memcmp(legacy_fog,fog,3)){
        gl_Uniform4f(r.fog_uniform,fog[0]/255.f,fog[1]/255.f,fog[2]/255.f,visibility);
        legacy_visibility=visibility;memcpy(legacy_fog,fog,3);
    }
    legacy_material_valid=1;return 1;
}
static int legacy_haze_end(int x,int y,int width,int height){
    if(!haze.program){
        const char *fs="#version 110\n" GP_HAZE_GLSL
            "uniform int background;void main(){vec2 h=haze_factors(gl_FragCoord.xy,background!=0?0.0:gl_FragCoord.w);"
            "gl_FragColor=vec4(haze_added(gl_FragCoord.xy,h.y),1.0-h.x);}";
        haze.program=legacy_haze_program(fs);if(!haze.program)return 0;
    }
    gl_UseProgram(haze.program);legacy_scene_bound=0;haze_uniforms(haze.program);
    gl_Enable(GL_SCISSOR_TEST);gl_Scissor(x,y,width,height);
    gl_Enable(GL_DEPTH_TEST);gl_DepthFunc(GL_EQUAL);gl_DepthMask(GL_FALSE);
    gl_Disable(GL_ALPHA_TEST);gl_Disable(GL_POLYGON_OFFSET_FILL);gl_Disable(GL_FOG);
    gl_Enable(GL_BLEND);gl_BlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    gl_StencilMask(0xff);gl_ClearStencil(0);gl_Clear(GL_STENCIL_BUFFER_BIT);
    gl_Enable(GL_STENCIL_TEST);gl_StencilFunc(GL_EQUAL,0,0xff);gl_StencilOpSeparate(GL_FRONT_AND_BACK,GL_KEEP,GL_KEEP,GL_INCR);
    gl_Uniform1i(haze_locations_for(haze.program)->background,1);
    legacy_Begin(GL_TRIANGLES);legacy_Vertex4f(-1,-1,1,1);legacy_Vertex4f(3,-1,1,1);legacy_Vertex4f(-1,3,1,1);legacy_End();
    gl_Uniform1i(haze_locations_for(haze.program)->background,0);
    for(size_t i=0;i<haze.run_count;i++){
        const haze_coverage_run *run=&haze.runs[i];
        if(run->decal){gl_Enable(GL_POLYGON_OFFSET_FILL);gl_PolygonOffset(0,-1);}else gl_Disable(GL_POLYGON_OFFSET_FILL);
        legacy_Begin(run->primitive);
        for(size_t j=run->first;j<run->first+run->count;j++){
            const haze_position *v=&haze.vertices[haze.indices[j]];float w=1/v->reciprocal_w;
            legacy_Vertex4f((v->x/r.info.logical_width*2-1)*w,(1-v->y/r.info.logical_height*2)*w,(v->depth*2-1)*w,w);
        }
        legacy_End();
    }
    gl_Disable(GL_POLYGON_OFFSET_FILL);gl_Disable(GL_STENCIL_TEST);gl_Disable(GL_SCISSOR_TEST);gl_UseProgram(0);
    haze.composited=1;haze.last_mode=-1;return check_gl("legacy haze coverage");
}
