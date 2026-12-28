/* OEM 0x496C30 projected, flat-colour polygon. All model transforms, lighting,
 * culling and clipping have already happened before this engine boundary.
 * No D3D vertex/instruction buffers are read or generated. */
#include "engine_geometry.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int gp_engine_scratch_read(void *context,uint32_t address,void *out,size_t size){
    const gp_engine_scratch *a=context;
    if(!a || !a->bytes || !out || address<a->first || address>=a->end || size>a->end-address)return 0;
    memcpy(out,a->bytes+(address-a->first),size);
    return 1;
}

static int error(char *out,size_t size,const char *message){if(out && size)snprintf(out,size,"%s",message);return 0;}
static int bytes(const gp_engine_view *view,uint32_t base,size_t offset,void *out,size_t size){
    if(offset>UINT32_MAX-base || size>UINT32_MAX-(base+(uint32_t)offset))return 0;
    return view->read(view->context,base+(uint32_t)offset,out,size);
}
static int word(const gp_engine_view *view,uint32_t base,size_t offset,uint32_t *out){
    uint8_t b[4];if(!bytes(view,base,offset,b,4))return 0;
    *out=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;return 1;
}
static int edge(const gp_engine_view *view,uint32_t address,uint32_t *next,uint32_t *a,uint32_t *b,int textured){
    return address && word(view,address,0,next) && word(view,address,4,a) && word(view,address,8,b) && *a && *b && (textured || *a!=*b);
}
/* Keep range and lifetime checks on linked edge data. The clipper
 * produces contiguous next/A/B/UV records. A sparse reader can decline
 * a combined span, in which case the individual reads still apply. */
static int lit_edge(const gp_engine_view *view,uint32_t address,uint32_t *next,uint32_t *a,uint32_t *b,uint32_t uv[2]){
    uint32_t e[5];
    if(!address || !bytes(view,address,0,e,sizeof e))return 0;
    *next=e[0];*a=e[1];*b=e[2];uv[0]=e[3];uv[1]=e[4];
    return *a && *b;
}
static int decode_face(const gp_engine_view *view,uint32_t face_address,const uint8_t *tint,int preserve_projected_xy,uint32_t *uv_keys,gp_engine_face *out,char *message,size_t message_size){
    if(!view || !view->read || !out || view->width<=0 || view->height<=0 || !isfinite(view->near_depth) || !isfinite(view->far_depth) || view->near_depth<=0 || view->far_depth<=view->near_depth)return error(message,message_size,"Invalid native engine view");
    gp_engine_face face;uint32_t first,next,a,b;uint8_t colour_index,palette[3]={0};
    uint32_t pair[2];
    if(!word(view,face_address,0,&first))return error(message,message_size,"Missing projected face or edge");
    int combined=uv_keys && lit_edge(view,first,&next,&a,&b,pair);
    if((!combined && !edge(view,first,&next,&a,&b,tint!=NULL)) || !next)return error(message,message_size,"Missing projected face or edge");
    if(!tint && (!bytes(view,face_address,4,&colour_index,1) || !bytes(view,view->palette,(size_t)colour_index*3,palette,3) || palette[0]>63 || palette[1]>63 || palette[2]>63))return error(message,message_size,"Missing original RGB6 face palette");
    face.palette_index=tint?0:colour_index;
    uint32_t next_next,next_a,next_b;if(!edge(view,next,&next_next,&next_a,&next_b,tint!=NULL))return error(message,message_size,"Missing next projected edge");
    /* Linked textured OEM 4988E0/49ADE0 consumes an edge stream, not a
     * validated closed ring. If first A is absent from the next edge it
     * starts at A; later edges choose B when A matches, otherwise A.
     * Degenerate/disconnected endpoints and an open tail are legal here.
     * Keep checked reads, cycle/capacity bounds, and flat-face validation. */
    uint32_t current,end;int shared_a=a==next_a || a==next_b;
    if(shared_a){current=b;end=a;}else if(tint || b==next_a || b==next_b){current=a;end=b;}else return error(message,message_size,"Disconnected projected polygon");
    uint32_t uv=0,uv_end=0;
    if(combined) {
        uv=pair[shared_a];uv_end=pair[!shared_a];
        if(!uv||!uv_end)return error(message,message_size,"Missing projected face UV edge records");
    }else if(tint && (!word(view,first,shared_a?16:12,&uv) || !word(view,first,shared_a?12:16,&uv_end) || !uv || !uv_end))return error(message,message_size,"Missing projected face UV edge records");
    uint32_t start=current,edge_address=first,seen[GP_ENGINE_FACE_VERTICES];size_t count=0;
    for(;;){
        if(count==GP_ENGINE_FACE_VERTICES)return error(message,message_size,"Projected polygon exceeds native bounded capacity");
        for(size_t i=0;i<count;i++)if(seen[i]==edge_address)return error(message,message_size,"Cyclic projected edge list");
        seen[count]=edge_address;
        uint8_t xy[4];uint32_t qdepth;
        uint8_t vertex[30];
        if(uv_keys && bytes(view,current,0,vertex,sizeof vertex)){
            memcpy(xy,vertex,4);memcpy(&qdepth,vertex+26,4);
        }else if(!bytes(view,current,0,xy,4) || !word(view,current,0x1a,&qdepth))return error(message,message_size,"Missing projected vertex");
        int16_t sx=(int16_t)((unsigned)xy[0]|(unsigned)xy[1]<<8),sy=(int16_t)((unsigned)xy[2]|(unsigned)xy[3]<<8);
        int64_t x=(int64_t)sx+view->origin_x,y=(int64_t)view->origin_y-sy;
        double z=(double)((int64_t)(int16_t)(qdepth>>16)+view->depth_bias);
        if(z<=0 || (double)z<view->near_depth || (double)z>view->far_depth)return error(message,message_size,"Projected depth lies outside the supplied engine view");
        if(preserve_projected_xy&&view->depth_scale>0)z*=view->depth_scale;
        gp_render_vertex *v=&face.vertices[count];
        /* GPU clipping must interpolate UV and reciprocal depth at the edge.
         * Moving XY alone onto the viewport squeezes the entire texture. */
        v->x=(float)(preserve_projected_xy?x:x<0?0:x>=view->width?view->width-1:x);
        v->y=(float)(preserve_projected_xy?y:y<0?0:y>=view->height?view->height-1:y);
        v->depth=(float)((double)view->far_depth/(view->far_depth-view->near_depth)*(1.0-view->near_depth/(double)z));
        if(v->depth<0)v->depth=0;
        if(v->depth>1)v->depth=1;
        v->reciprocal_w=1.0f/(float)z;
        if(tint){
            if(uv_keys)uv_keys[count]=uv;
            uint32_t u,w,coords[2];
            if(uv_keys && bytes(view,uv,0,coords,sizeof coords)){u=coords[0];w=coords[1];}
            else if(!word(view,uv,0,&u) || !word(view,uv,4,&w))return error(message,message_size,"Missing projected UV values");
            /* OEM 4FD51C/4FD534 = 1/65535; upload scale is image_width /
             * (255 * atlas_width). Dedicated native textures remove only
             * atlas placement, leaving the original UV domain unchanged. */
            v->u=(float)((double)u*(double)0x1.0001p-16f/255.0);
            v->v=(float)((double)w*(double)0x1.0001p-16f/255.0);
            memcpy(v->rgba,tint,4);
        }else{v->u=v->v=0;for(int i=0;i<3;i++)v->rgba[i]=(uint8_t)(palette[i]<<2);v->rgba[3]=255;}
        count++;
        if(!next){if(!tint && end!=start)return error(message,message_size,"Projected polygon does not close");break;}
        edge_address=next;current=end;uv=uv_end;
        combined=uv_keys && lit_edge(view,edge_address,&next,&a,&b,pair);
        if(!combined && !edge(view,edge_address,&next,&a,&b,tint!=NULL))return error(message,message_size,"Missing projected edge");
        int follows_a=a==current;
        if(follows_a)end=b;else if(tint || b==current)end=a;else return error(message,message_size,"Disconnected projected polygon");
        if(combined){
            uv_end=pair[follows_a];
            if(!uv_end)return error(message,message_size,"Missing projected continuation UV record");
        }else if(tint && (!word(view,edge_address,follows_a?16:12,&uv_end) || !uv_end))return error(message,message_size,"Missing projected continuation UV record");
    }
    if(count<3)return error(message,message_size,"Projected polygon has fewer than three vertices");
    face.vertex_count=count;face.index_count=(count-2)*3;
    for(size_t i=0;i<count-2;i++){face.indices[i*3]=0;face.indices[i*3+1]=(uint32_t)i+1;face.indices[i*3+2]=(uint32_t)i+2;}
    /* Commit only after validating the final edge. The reference decoder
     * exposes a canonical zero-filled record. GPU callers consume the spans. */
    if(!preserve_projected_xy)memset(out,0,sizeof *out);
    out->palette_index=face.palette_index;
    out->vertex_count=count;out->index_count=face.index_count;
    memcpy(out->vertices,face.vertices,count*sizeof *face.vertices);
    memcpy(out->indices,face.indices,face.index_count*sizeof *face.indices);
    if(message && message_size)message[0]=0;
    return 1;
}
int gp_engine_decode_flat_face(const gp_engine_view *view,uint32_t address,gp_engine_face *out,char *message,size_t size){return decode_face(view,address,NULL,0,NULL,out,message,size);}
int gp_engine_decode_flat_face_for_gpu(const gp_engine_view *view,uint32_t address,gp_engine_face *out,char *message,size_t size){return decode_face(view,address,NULL,1,NULL,out,message,size);}
int gp_engine_decode_textured_face(const gp_engine_view *view,uint32_t address,const uint8_t tint[4],gp_engine_face *out,char *message,size_t size){
    if(!tint)return error(message,size,"Missing native texture tint");
    return decode_face(view,address,tint,0,NULL,out,message,size);
}
int gp_engine_decode_textured_face_for_gpu(const gp_engine_view *view,uint32_t address,const uint8_t tint[4],gp_engine_face *out,char *message,size_t size){
    if(!tint)return error(message,size,"Missing native texture tint");
    return decode_face(view,address,tint,1,NULL,out,message,size);
}
int gp_engine_decode_lit_edges(const gp_engine_view *view,uint32_t address,const uint8_t tint[4],uint32_t *uv_keys,gp_engine_face *out,char *message,size_t size){
    if(!tint)return error(message,size,"Missing native texture tint");
    return decode_face(view,address,tint,1,uv_keys,out,message,size);
}
