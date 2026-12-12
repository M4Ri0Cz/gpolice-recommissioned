/* Shared settings-page atlas loader. The owner supplies s.font and renderer API. */
typedef struct {uint32_t texture;float advance[96];int cell_w,cell_h;} font_atlas;
static font_atlas fonts[2];
static int font_failed;

static int font_failure(const char *reason){
 if(!font_failed)fprintf(stderr,"[settings-font] ERROR path=\"%s\": %s; Graphics Setup and Control Setup text unavailable. Restore approved GraphicsInterface.bin and restart.\n",s.font,reason);
 font_failed=1;return 0;
}
static int atlas(int which){
 font_atlas *a=&fonts[which];if(a->texture)return 1;if(font_failed)return 0;
 /* Exact accepted v4 glyph pixels; fixed-size alpha format bounds all reads. */
 FILE *file=fopen(s.font,"rb");if(!file){char reason[256];snprintf(reason,sizeof reason,"cannot open font (%s)",strerror(errno));return font_failure(reason);}
 unsigned char header[104];const size_t pixels=4096u*1728u;
 if(fread(header,1,sizeof header,file)!=sizeof header||memcmp(header,"GPUIF001",8)){fclose(file);return font_failure("truncated header or invalid GPUIF001 signature");}
 for(int i=0;i<96;i++)if(!header[8+i]||header[8+i]>16){fclose(file);return font_failure("invalid glyph advance (expected 1..16)");}
 uint8_t *alpha=malloc(pixels),*rgba=malloc(pixels*4);
 if(!alpha||!rgba){free(alpha);free(rgba);fclose(file);return font_failure("cannot allocate font atlas buffers");}
 int valid=fread(alpha,1,pixels,file)==pixels&&fgetc(file)==EOF;fclose(file);
 if(!valid){free(alpha);free(rgba);return font_failure("invalid atlas length (expected exactly 7077992 bytes)");}
 for(size_t i=0;i<pixels;i++){rgba[i*4]=rgba[i*4+1]=rgba[i*4+2]=255;rgba[i*4+3]=alpha[i];}
 for(int i=0;i<96;i++)a->advance[i]=header[8+i]*16;
 a->cell_w=256;a->cell_h=288;a->texture=gp_render_texture_rgba(4096,1728,rgba,pixels*4,1);
 free(alpha);free(rgba);if(!a->texture)return font_failure("GPU font texture upload failed");
 fprintf(stderr,"[settings-font] loaded path=\"%s\" atlas=%d format=GPUIF001 size=4096x1728\n",s.font,which);return 1;
}
