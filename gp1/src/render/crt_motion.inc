/* Independently compressed corrections to the still room. Only the frame
 * visible at presentation time is read, even after a long gameplay session. */
#include <zlib.h>
#include "../../../shared/readonly_file.h"
enum { HQ_WIDTH=1280, HQ_HEIGHT=550, HQ_RATE=24, HQ_FRAMES=384,
       HQ_BYTES=4+HQ_WIDTH*HQ_HEIGHT*3 };
static struct {
    FILE *file;
    long offsets[HQ_FRAMES+1];
    uint8_t *packed,*pixels;
    GLuint texture;
    int attempted,frame;
    double start;
    float left_lamp,right_lamp;
} hq;

static void hq_release(void){
    if(hq.file)fclose(hq.file);
    free(hq.packed);free(hq.pixels);
    if(hq.texture)gl_DeleteTextures(1,&hq.texture);
    memset(&hq,0,sizeof hq);
}
static int hq_fallback(const char *reason){
    fprintf(stderr,"[native-crt] Headquarters animation %s; using the still room\n",reason);
    hq_release();hq.attempted=1;
    return 0;
}
static int hq_open(double now){
    hq.attempted=1;
    const char *slash=strrchr(crt.asset,'/');
#ifdef _WIN32
    const char *back=strrchr(crt.asset,'\\');if(back&&(!slash||back>slash))slash=back;
#endif
    size_t dir=slash?(size_t)(slash-crt.asset+1):0;
    char path[sizeof crt.asset];
    if(snprintf(path,sizeof path,"%.*sGPoliceMonitor.motion",(int)dir,crt.asset)>=(int)sizeof path)
        return hq_fallback("path is too long");
    hq.file=gp_readonly_stream(path);
    if(!hq.file)return hq_fallback("is unavailable");
    uint8_t header[24],index[4*HQ_FRAMES];
    if(fread(header,1,sizeof header,hq.file)!=sizeof header || memcmp(header,"GPHQANI2",8) ||
       crt_word(header+8)!=HQ_WIDTH || crt_word(header+12)!=HQ_HEIGHT ||
       crt_word(header+16)!=HQ_RATE || crt_word(header+20)!=HQ_FRAMES ||
       fread(index,1,sizeof index,hq.file)!=sizeof index)return hq_fallback("has an invalid header");
    hq.offsets[0]=sizeof header+sizeof index;
    uint32_t largest=0;
    for(int i=0;i<HQ_FRAMES;++i){
        uint32_t size=crt_word(index+i*4);
        if(!size || size>compressBound(HQ_BYTES))return hq_fallback("has an invalid frame size");
        hq.offsets[i+1]=hq.offsets[i]+(long)size;
        if(size>largest)largest=size;
    }
    if(fseek(hq.file,0,SEEK_END) || ftell(hq.file)!=hq.offsets[HQ_FRAMES])
        return hq_fallback("has an invalid length");
    hq.packed=malloc(largest);hq.pixels=malloc(HQ_BYTES);
    if(!hq.packed || !hq.pixels)return hq_fallback("could not allocate frame buffers");
    if(!new_texture_name(&hq.texture,"headquarters"))return hq_fallback("has no texture name");
    gl_BindTexture(GL_TEXTURE_2D,hq.texture);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    gl_TexImage2D(GL_TEXTURE_2D,0,GL_RGB8,HQ_WIDTH,HQ_HEIGHT,0,GL_RGB,GL_UNSIGNED_BYTE,NULL);
    if(gl_GetError()!=GL_NO_ERROR)return hq_fallback("texture allocation failed");
    hq.frame=-1;hq.start=now;
    fprintf(stderr,"[native-crt] Animated headquarters: %d frames at %d Hz\n",HQ_FRAMES,HQ_RATE);
    return 1;
}
static int hq_frame(double now){
    return (int)(fmod(now-hq.start,(double)HQ_FRAMES/HQ_RATE)*HQ_RATE);
}
static int hq_bind(double now){
    if(!hq.attempted)hq_open(now);
    if(!hq.file)return 0;
    gl_BindTexture(GL_TEXTURE_2D,hq.texture);
    int frame=hq_frame(now);
    if(frame==hq.frame)return 1;
    size_t size=(size_t)(hq.offsets[frame+1]-hq.offsets[frame]);
    uLongf bytes=HQ_BYTES;
    if(fseek(hq.file,hq.offsets[frame],SEEK_SET) || fread(hq.packed,1,size,hq.file)!=size ||
       uncompress(hq.pixels,&bytes,hq.packed,size)!=Z_OK || bytes!=HQ_BYTES)
        return hq_fallback("has a damaged frame");
    gl_PixelStorei(GL_UNPACK_ALIGNMENT,1);
    gl_TexSubImage2D(GL_TEXTURE_2D,0,0,0,HQ_WIDTH,HQ_HEIGHT,GL_RGB,GL_UNSIGNED_BYTE,hq.pixels+4);
    uint32_t gains=crt_word(hq.pixels);
    hq.left_lamp=(gains&0xffff)/4096.f;hq.right_lamp=(gains>>16)/4096.f;
    hq.frame=frame;
    return 1;
}
