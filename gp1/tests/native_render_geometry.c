#include "engine_geometry.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

static uint8_t data[4096];
static int read_bytes(void *context,uint32_t address,void *out,size_t size){
    (void)context;if(address>sizeof data || size>sizeof data-address)return 0;
    memcpy(out,data+address,size);return 1;
}
/* A checked reader can expose each field but decline a combined span. */
static int sparse(void *context,uint32_t address,void *out,size_t size){
    if(size>4)return 0;
    return read_bytes(context,address,out,size);
}
static void word(uint32_t address,uint32_t value){for(unsigned i=0;i<4;i++)data[address+i]=(uint8_t)(value>>(i*8));}
static void edge(uint32_t address,uint32_t next,uint32_t a,uint32_t b){word(address,next);word(address+4,a);word(address+8,b);}
static void vertex(uint32_t address,int16_t x,int16_t y,int16_t z){word(address,(uint16_t)x|(uint32_t)(uint16_t)y<<16);word(address+0x1a,(uint32_t)(uint16_t)z<<16);}
int main(void){
    word(64,100);data[68]=1;data[1000+3]=63;data[1000+4]=20;data[1000+5]=5;
    edge(100,112,200,240);edge(112,124,240,280);edge(124,136,280,320);edge(136,0,320,200);
    vertex(200,-10,10,100);vertex(240,10,10,100);vertex(280,10,-10,200);vertex(320,-10,-10,200);
    gp_engine_view view={read_bytes,NULL,1000,160,120,80,60,0,1,1000};gp_engine_face face;char error[256];
    assert(gp_engine_decode_flat_face(&view,64,&face,error,sizeof error));
    assert(face.vertex_count==4 && face.index_count==6 && face.palette_index==1);
    assert(face.vertices[0].x==70 && face.vertices[0].y==50 && face.vertices[1].x==90 && face.vertices[1].y==50);
    assert(face.vertices[2].x==90 && face.vertices[2].y==70 && face.vertices[3].x==70 && face.vertices[3].y==70);
    assert(face.vertices[0].rgba[0]==252 && face.vertices[0].rgba[1]==80 && face.vertices[0].rgba[2]==20 && face.vertices[0].rgba[3]==255);
    assert(fabsf(face.vertices[0].reciprocal_w-.01f)<1e-7f && face.vertices[0].depth<face.vertices[2].depth);
    assert(face.indices[0]==0 && face.indices[1]==1 && face.indices[2]==2 && face.indices[3]==0 && face.indices[4]==2 && face.indices[5]==3);
    /* Reverse edge endpoints independently: topology determines orientation. */
    edge(112,124,280,240);edge(136,0,200,320);
    gp_engine_face reversed;assert(gp_engine_decode_flat_face(&view,64,&reversed,error,sizeof error));assert(!memcmp(&face,&reversed,sizeof face));
    gp_engine_face preserved=face;edge(136,100,200,320);assert(!gp_engine_decode_flat_face(&view,64,&face,error,sizeof error));assert(!memcmp(&face,&preserved,sizeof face));
    edge(136,0,200,320);edge(124,136,280,360);assert(!gp_engine_decode_flat_face(&view,64,&face,error,sizeof error));
    edge(124,136,280,320);word(200+0x1a,0);assert(!gp_engine_decode_flat_face(&view,64,&face,error,sizeof error));
    vertex(200,-1000,1000,100);assert(gp_engine_decode_flat_face(&view,64,&face,error,sizeof error));assert(face.vertices[0].x==0 && face.vertices[0].y==0);
    assert(gp_engine_decode_flat_face_for_gpu(&view,64,&reversed,error,sizeof error));
    assert(reversed.vertices[0].x==-920 && reversed.vertices[0].y==-940);
    assert(reversed.vertices[0].reciprocal_w==face.vertices[0].reciprocal_w);
    /* Textured paths carry the preceding edge's endpoint UV across an edge
     * transition. The next edge's same-vertex UV may differ at a seam. */
    vertex(200,-10,10,100);word(64,1100);
    for(unsigned i=0;i<4;i++){
        uint32_t e=1100+i*20;edge(e,i==3?0:e+20,200+i*40,200+(i+1)%4*40);
        word(e+12,1500+i*8);word(e+16,1500+(i+1)%4*8);
        word(1500+i*8,i==1||i==2?16711425:0);word(1504+i*8,i>=2?16711425:0);
    }
    uint8_t tint[]={17,98,203,255};assert(gp_engine_decode_textured_face(&view,64,tint,&face,error,sizeof error));
    assert(face.vertices[0].u==0 && face.vertices[0].v==0 && fabsf(face.vertices[1].u-1)<1e-6f && face.vertices[1].v==0);
    assert(fabsf(face.vertices[2].u-1)<1e-6f && fabsf(face.vertices[2].v-1)<1e-6f && face.vertices[3].u==0);
    assert(!memcmp(face.vertices[2].rgba,tint,4));
    word(1120+12,1600);word(1600,1234);word(1604,5678);
    assert(gp_engine_decode_textured_face(&view,64,tint,&reversed,error,sizeof error));assert(!memcmp(&face,&reversed,sizeof face));
    /* The lamp side channel must use the preceding edge's UV identity too. */
    uint32_t keys[GP_ENGINE_FACE_VERTICES];
    assert(gp_engine_decode_lit_edges(&view,64,tint,keys,&reversed,error,sizeof error));
    assert(reversed.vertex_count==4 && keys[0]==1500 && keys[1]==1508 && keys[2]==1516 && keys[3]==1524);
    gp_engine_view split=view;split.read=sparse;
    gp_engine_face separate;uint32_t sparse_keys[GP_ENGINE_FACE_VERTICES];
    assert(gp_engine_decode_lit_edges(&split,64,tint,sparse_keys,&separate,error,sizeof error));
    assert(separate.vertex_count==4 && separate.index_count==6);
    assert(!memcmp(separate.vertices,reversed.vertices,4*sizeof *separate.vertices));
    assert(!memcmp(separate.indices,reversed.indices,6*sizeof *separate.indices));
    assert(!memcmp(keys,sparse_keys,4*sizeof *keys));
    /* Same decoder with only the live prefix of the frame arena.
     * Offset guest addresses and exact-end reads must work. */
    gp_engine_scratch arena={data+64,64,1532};
    gp_engine_view local=view;
    local.read=gp_engine_scratch_read;
    local.context=&arena;
    uint32_t guard=42;
    assert(!gp_engine_scratch_read(&arena,63,&guard,1));
    assert(!gp_engine_scratch_read(&arena,1532,&guard,1));
    assert(!gp_engine_scratch_read(&arena,1531,&guard,SIZE_MAX));
    assert(!gp_engine_scratch_read(&arena,UINT32_MAX,&guard,4) && guard==42);
    gp_engine_face bounded;
    uint32_t direct_keys[GP_ENGINE_FACE_VERTICES];
    assert(gp_engine_decode_lit_edges(&local,64,tint,direct_keys,&bounded,error,sizeof error));
    assert(bounded.vertex_count==4 && bounded.index_count==6);
    assert(!memcmp(direct_keys,keys,4*sizeof *keys));
    assert(!memcmp(bounded.vertices,reversed.vertices,4*sizeof *bounded.vertices));
    assert(!memcmp(bounded.indices,reversed.indices,6*sizeof *bounded.indices));
    arena.end--;
    assert(!gp_engine_decode_lit_edges(&local,64,tint,direct_keys,&bounded,error,sizeof error));
    assert(!memcmp(bounded.vertices,reversed.vertices,4*sizeof *bounded.vertices));
    arena.end++;
    /* Reversed first edge and a bad UV pointer at the far end. */
    edge(1100,1120,240,200);word(1112,1508);word(1116,1500);
    assert(gp_engine_decode_lit_edges(&view,64,tint,keys,&reversed,error,sizeof error));
    assert(!memcmp(keys,sparse_keys,4*sizeof *keys));
    assert(!memcmp(separate.vertices,reversed.vertices,4*sizeof *separate.vertices));
    assert(gp_engine_decode_lit_edges(&local,64,tint,direct_keys,&bounded,error,sizeof error));
    assert(!memcmp(direct_keys,keys,4*sizeof *keys));
    assert(!memcmp(bounded.vertices,reversed.vertices,4*sizeof *bounded.vertices));
    word(1156,4092);
    assert(!gp_engine_decode_lit_edges(&local,64,tint,direct_keys,&bounded,error,sizeof error));
    assert(!gp_engine_decode_lit_edges(&view,64,tint,keys,&reversed,error,sizeof error));
    assert(!memcmp(separate.vertices,reversed.vertices,4*sizeof *separate.vertices));
    edge(1100,1120,200,240);word(1112,1500);word(1116,1508);word(1156,1524);
    /* OEM textured edge streams keep drawing across nonmatching endpoints.
     * The current vertex/UV come from the preceding edge; the following UV
     * comes from the selected endpoint slot, even when A and B alias. */
    word(1140+4,200);word(1140+8,240);
    assert(gp_engine_decode_textured_face_for_gpu(&view,64,tint,&reversed,error,sizeof error));
    assert(reversed.vertex_count==4 && reversed.vertices[3].x==70);
    word(1140+4,280);word(1140+8,280);
    assert(gp_engine_decode_textured_face(&view,64,tint,&reversed,error,sizeof error));
    assert(reversed.vertex_count==4 && reversed.vertices[3].u==0);
    word(1160,1100);preserved=reversed;
    assert(!gp_engine_decode_lit_edges(&local,64,tint,direct_keys,&bounded,error,sizeof error));
    assert(!gp_engine_decode_textured_face(&view,64,tint,&reversed,error,sizeof error));
    assert(!memcmp(&preserved,&reversed,sizeof reversed));
    word(1160,0);word(1140+4,280);word(1140+8,320);
    reversed=face;
    word(1120+16,UINT32_MAX-1);assert(!gp_engine_decode_textured_face(&view,64,tint,&reversed,error,sizeof error));
    assert(!memcmp(&face,&reversed,sizeof face));
    assert(!gp_engine_decode_flat_face(&view,UINT32_MAX-1,&face,error,sizeof error));
    view.near_depth=0;assert(!gp_engine_decode_flat_face(&view,64,&face,error,sizeof error));
    gp_engine_sprite sprite={0,0,100,50,-20,-10,200,100,{17,98,203,128}};gp_engine_rect viewport={5,7,120,60};
    assert(gp_engine_decode_sprite(&sprite,&viewport,100,50,&face,error,sizeof error));assert(face.vertex_count==4);
    assert(face.vertices[0].x==5 && face.vertices[0].y==7 && face.vertices[2].x==125 && face.vertices[2].y==67);
    assert(fabsf(face.vertices[0].u-.1f)<1e-6f && fabsf(face.vertices[0].v-.1f)<1e-6f && fabsf(face.vertices[2].u-.7f)<1e-6f && fabsf(face.vertices[2].v-.7f)<1e-6f);
    assert(face.vertices[0].rgba[0]==17 && face.vertices[0].rgba[3]==128);
    sprite.x=-300;assert(gp_engine_decode_sprite(&sprite,&viewport,100,50,&face,error,sizeof error)&&!face.index_count);
    sprite.x=0;sprite.source_width=101;preserved=face;assert(!gp_engine_decode_sprite(&sprite,&viewport,100,50,&face,error,sizeof error)&&!memcmp(&face,&preserved,sizeof face));
    sprite=(gp_engine_sprite){10,5,60,30,-5,-3,0,0,{0}};
    assert(gp_engine_decode_flagged_sprite(&sprite,&viewport,100,50,8|2|1,1,&face,error,sizeof error));
    assert(face.vertex_count==4 && face.vertices[0].x==60 && face.vertices[0].y==7 && face.vertices[1].x==60 && face.vertices[1].y==34);
    assert(fabsf(face.vertices[0].u-.7f)<1e-6f && fabsf(face.vertices[0].v-.15f)<1e-6f && face.vertices[0].rgba[3]==128);
    assert(gp_engine_decode_flagged_sprite(&sprite,&viewport,100,50,8|2|1,0,&face,error,sizeof error)&&face.vertices[0].rgba[3]==255);
    sprite.source_x=-1;preserved=face;assert(!gp_engine_decode_flagged_sprite(&sprite,&viewport,100,50,0,1,&face,error,sizeof error)&&!memcmp(&face,&preserved,sizeof face));
    puts("PASS original projected edge topology, RGB6 colour, depth, UV domain and edge seam continuity, tint, clipping and fail-before-output malformed data");
}
