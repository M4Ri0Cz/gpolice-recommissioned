/* Private opt-in shadow experiment. A map-local mask from grounded,
 * static coarse and medium models. No camera visibility or previous-frame
 * coverage participates in the bake. See docs/SURFACE-SHADING.md. */
#include "relief_visibility.h"
/* A linked list of the grounded static pieces. Triangles use the actual
 * packed SHP faces, including roofs and angled walls. The base hull is
 * only for contact darkening and rejecting a lamp embedded in its host. */
typedef struct { uint16_t v[3]; } sr_triangle;
typedef struct sr_building {
    struct sr_building *next;
    sr_vertex *v;
    sr_triangle *faces;
    sr_edge *base;
    int sides,n;
    float left,right,near_z,far_z,top;
} sr_building;

enum { SR_VERTS=512, SR_DIM=4096, SR_MAX_CELLS=32 };
typedef struct {
    uint8_t *mask;
    int w,h,step,ox,oz,blocks;
    int *floor;
    unsigned models,grounded,casters,triangles;
    sr_building *buildings;
} sr_map;

static int sr_floor(const sr_map *map,int x,int z,int *floor) {
    int a=(x-map->ox)>>15,b=(z-map->oz)>>15;
    if(a<0||b<0||a>=map->blocks||b>=4*sl.H)return 0;
    *floor=map->floor[b*map->blocks+a];
    return 1;
}
/* Read the same two packed vertex formats as piece_offset. The slot holds a
 * handle to the relocated SHP. Reject absent handles and oversized shapes. */
static int sr_vertices(uint32_t slot,int yaw,sr_vertex *v,uint32_t *model) {
    uint32_t handle,shape;
    uint8_t header[38],raw[16384];
    if(!hle_vm_read(slot,&handle,4)||!handle||(handle&3u)||
       !hle_vm_read(handle,&shape,4)||!shape||(shape&3u)||
       !hle_vm_read(shape,header,sizeof header))return 0;
    uint16_t scale=(uint16_t)b16s(header+8);
    int n=(uint16_t)b16s(header+10),fmt=header[2]&3;
    if(!scale||n<3||n>SR_VERTS||(fmt!=1&&fmt!=2))return 0;
    uint32_t data;memcpy(&data,header+34,4);
    if(!data)return 0;
    int off=0,axis[3]={0},count[3]={0};
    if(fmt==2){
        if(!hle_vm_read(data,raw,6))return 0;
        off=6;
        for(int j=0;j<3;j++){
            axis[j]=off;
            count[j]=(uint16_t)b16s(raw+2*j);
            off+=2*count[j];
        }
    }
    if((size_t)(off+6*n)>sizeof raw||!hle_vm_read(data,raw,off+6*n))return 0;
    const double radians=yaw*(6.28318530717958647692/65536.);
    float c=(float)(cos(radians)*scale/256.),s=(float)(sin(radians)*scale/256.);
    for(int i=0;i<n;i++){
        int u[3];
        for(int j=0;j<3;j++){
            u[j]=b16s(raw+off+i*6+2*j);
            if(fmt==2){
                int k=u[j]&32767;
                if(k>=count[j])return 0;
                u[j]=b16s(raw+axis[j]+2*k)*(u[j]<0?-1:1);
            }
        }
        v[i]=(sr_vertex){c*u[0]+s*u[2],c*u[2]-s*u[0],u[1]*(scale/256.f)};
    }
    *model=shape;
    return n;
}
static void sr_free_buildings(sr_building *p) {
    while (p) {
        sr_building *next=p->next;
        free(p->v);free(p->faces);free(p->base);free(p);
        p=next;
    }
}
static void sr_add_building(sr_map *map,uint32_t shape,sr_vertex *v,int n,
                            int x,int y,int z,sr_edge *edges,int sides) {
    uint16_t count;
    uint32_t table;
    if (!hle_vm_read(shape+14,&count,2)||!count||count>2048||
        !hle_vm_read(shape+54,&table,4)||!table) return;
    sr_building *p=calloc(1,sizeof *p);
    if (!p) return;
    p->v=malloc((size_t)n*sizeof *p->v);
    p->base=malloc((size_t)sides*sizeof *p->base);
    p->faces=malloc((size_t)count*6*sizeof *p->faces);
    if (!p->v||!p->base||!p->faces) { sr_free_buildings(p);return; }
    p->sides=sides;
    for (int i=0;i<sides;i++) {
        p->base[i]=edges[i];p->base[i].x+=x;p->base[i].z+=z;
    }
    for (int i=0;i<n;i++) {
        sr_vertex q=p->v[i]=(sr_vertex){v[i].x+x,v[i].z+z,v[i].y+y};
        if (!i||q.x<p->left) p->left=q.x;
        if (!i||q.x>p->right) p->right=q.x;
        if (!i||q.z<p->near_z) p->near_z=q.z;
        if (!i||q.z>p->far_z) p->far_z=q.z;
        if (!i||q.y>p->top) p->top=q.y;
    }
    for (int i=0;i<count;i++) {
        uint32_t face;
        uint16_t corners,indices[8];
        if (!hle_vm_read(table+4u*i,&face,4)||!face||
            !hle_vm_read(face+2,&corners,2)||corners<3||corners>8||
            !hle_vm_read(face+4+2u*corners,indices,2u*corners)) continue;
        for (int k=2;k<corners;k++) {
            if (indices[0]>=n||indices[k-1]>=n||indices[k]>=n) continue;
            p->faces[p->n++]=(sr_triangle){{indices[0],indices[k-1],indices[k]}};
        }
    }
    if (!p->n) { sr_free_buildings(p);return; }
    p->next=map->buildings;
    map->buildings=p;
    map->triangles+=p->n;
    map->casters++;
}

static void sr_piece(sr_map *map,uint32_t slot,int yaw,int x,int y,int z) {
    int floor;
    if(!sr_floor(map,x,z,&floor))return;
    sr_vertex verts[SR_VERTS];
    uint32_t shape;
    int n=sr_vertices(slot,yaw,verts,&shape);
    if(!n)return;
    ++map->models;
    float bottom=1e9f,top=-1e9f;
    for(int j=0;j<n;j++){
        float h=verts[j].y+(y-floor);
        if(h<bottom)bottom=h;
        if(h>top)top=h;
    }
    if(bottom>1152.f||bottom< -4096.f||top<2600.f)return;
    sr_point points[SR_VERTS],hull[2*SR_VERTS];
    int used=0;
    for(int j=0;j<n;j++){
        if(verts[j].y+y-floor>bottom+fminf(4096.f,.25f*(top-bottom)))continue;
        points[used++]=(sr_point){verts[j].x,verts[j].z};
    }
    int base=sr_hull(points,used,hull);
    if(base<3)return;
    sr_edge edges[SR_VERTS];
    sr_edges(hull,base,edges);
    float area=0.f;
    for(int j=1;j+1<base;j++)area+=sr_cross(hull[0],hull[j],hull[j+1]);
    if(area<2.f*1024.f*1024.f||area>2.f*65536.f*65536.f)return;
    ++map->grounded;
    if (!(gp_render_surface_relief()&4)) sr_add_building(map,shape,verts,n,x,y,z,edges,base);
    float left=1e9f,right=-1e9f,near_z=1e9f,far_z=-1e9f;
    for(int j=0;j<base;j++){
        left=fminf(left,hull[j].x);right=fmaxf(right,hull[j].x);
        near_z=fminf(near_z,hull[j].z);far_z=fmaxf(far_z,hull[j].z);
    }
    float radius=sr_contact_radius(top-bottom);
    int x0=(int)fmaxf(0,(x-map->ox+left-radius)/map->step);
    int x1=(int)fminf(map->w,(x-map->ox+right+radius)/map->step+1);
    int z0=(int)fmaxf(0,(z-map->oz+near_z-radius)/map->step);
    int z1=(int)fminf(map->h,(z-map->oz+far_z+radius)/map->step+1);
    for(int j=z0;j<z1;j++)for(int i=x0;i<x1;i++){
        int tx=map->ox+i*map->step+map->step/2,tz=map->oz+j*map->step+map->step/2;
        int other;
        if(!sr_floor(map,tx,tz,&other)||abs(other-floor)>2048)continue;
        float u=tx-x,w=tz-z;
        float distance=sr_base_distance(edges,base,u,w,radius);
        uint8_t alpha=sr_contact(distance,radius);
        uint8_t *p=&map->mask[j*map->w+i];
        if(*p<alpha)*p=alpha;
    }
}
static void sr_instances(sr_map *map,int medium,int type,int x,int y,int z,int r) {
    uint32_t counts=r32(sl.M+(medium?0x34:0x30)),starts=r32(sl.M+(medium?0x44:0x40));
    uint32_t instances=r32(sl.M+0x68),models=r32(sl.M+0x88);
    if(!counts||!starts||!instances||!models)return;
    int count=r8(counts+type);
    int start=r16(starts+4u*type);
    for(int i=0;i<count;i++){
        uint32_t inst=instances+20u*(start+i);
        int32_t dx=s32(inst),dz=s32(inst+8);
        turn(&dx,&dz,r);
        sr_piece(map,models+12u*r16(inst+14),r*16384+r16(inst+12),x+dx,y+s32(inst+4),z+dz);
    }
}
/* Weights on the same 4,096-unit lattice as the ground light. The union
 * of a block and its eight neighbours has at most 9 * 6 lamp identities.
 * Each grid node touches at most four blocks. Use the existing soft top
 * three, averaged over time (static lights only), with ground radius R. */
enum { SR_LIGHTS=54, SR_NODES=9 };
typedef struct {
    const lamp *source;
    float energy[SR_NODES][SR_NODES];
} sr_light;
static int sr_lights(sr_light *lights,int x,int z,int y) {
    int count=0;
    for (int j=0;j<SR_NODES;j++) for (int i=0;i<SR_NODES;i++) {
        int u=x+i*4096,v=z+j*4096,n=0;
        int slot[SL_POOL];
        for (int a=(u-1)>>15;a<=u>>15;a++) for (int b=(v-1)>>15;b<=v>>15;b++) {
            const list *pool=medium_list(a,b);
            if (!pool) continue;
            for (int k=0;k<pool->n;k++) {
                const lamp *l=pool->l+k;
                int id=0;
                while (id<count&&lights[id].source->key!=l->key) ++id;
                if (id==count) {
                    if (count==SR_LIGHTS) continue;
                    memset(&lights[count],0,sizeof lights[count]);
                    lights[count++].source=l;
                }
                int q=0;
                while (q<n&&slot[q]!=id) ++q;
                if (q==n&&n<SL_POOL) slot[n++]=id;
            }
        }
        int32_t strength[SL_POOL],weighted[SL_POOL];
        for (int k=0;k<n;k++) {
            const lamp *l=lights[slot[k]].source;
            strength[k]=sl_strength(sl_oct3(l->x-u,l->y-y,l->z-v),l->radius);
        }
        sl_corner_strengths(strength,n,3,weighted);
        for (int k=0;k<n;k++) {
            if (!weighted[k]) continue;
            sr_light *s=lights+slot[k];
            uint8_t rgb[3];
            sl_rgb(s->source->colour,rgb);
            s->energy[j][i]=weighted[k]*(rgb[0]+2*rgb[1]+rgb[2])/(4.f*255.f*255.f);
        }
    }
    return count;
}

/* Rasterise the union separately for each lamp before weighting its loss.
 * A wall between two surfaces can block different fractions on either side. */
static void sr_receive(sr_map *m,int x,int z,int y,int side,
                       uint8_t *hit,float *total,float *blocked,uint8_t *direct) {
    sr_light lights[SR_LIGHTS];
    int count=sr_lights(lights,x,z,y);
    memset(total,0,(size_t)side*side*sizeof *total);
    memset(blocked,0,(size_t)side*side*sizeof *blocked);
    int div=side/8;
    for (int k=0;k<count;k++) {
        const lamp *l=lights[k].source;
        float (*w)[SR_NODES]=lights[k].energy;
        int active=0;
        for (int j=0;j<9;j++) for (int i=0;i<9;i++) active|=w[j][i]>0.f;
        if (!active) continue;
        memset(hit,0,(size_t)side*side);
        sr_vertex light={(l->x-x)/(float)m->step,(l->z-z)/(float)m->step,l->y-y};
        float left=fminf(l->x,x),right=fmaxf(l->x,x+32768);
        float near_z=fminf(l->z,z),far_z=fmaxf(l->z,z+32768);
        if (light.y>0) for (const sr_building *p=m->buildings;p;p=p->next) {
            if (p->top<=y||p->left>=right||p->right<=left||
                p->near_z>=far_z||p->far_z<=near_z) continue;
            if (l->y<=p->top&&sr_inside(p->base,p->sides,l->x,l->z)>=0.f) continue;
            for (int f=0;f<p->n;f++) {
                sr_vertex tri[3];
                for (int i=0;i<3;i++) {
                    sr_vertex a=p->v[p->faces[f].v[i]];
                    tri[i]=(sr_vertex){(a.x-x)/m->step,(a.z-z)/m->step,a.y-y};
                }
                sr_project(hit,side,light,tri);
            }
        }
        for (int j=0;j<side;j++) {
            int b=j/div;
            float v=(j%div+.5f)/div;
            for (int a=0;a<8;a++) {
                float e=w[b][a]+(w[b+1][a]-w[b][a])*v;
                float h=w[b][a+1]+(w[b+1][a+1]-w[b][a+1])*v;
                if (e==0.f&&h==0.f) continue;
                for (int i=0;i<div;i++) {
                    float energy=e+(h-e)*((i+.5f)/div);
                    int t=j*side+a*div+i;
                    total[t]+=energy;
                    if (hit[t]) blocked[t]+=energy;
                }
            }
        }
    }
    int ox=(x-m->ox)/m->step,oz=(z-m->oz)/m->step;
    for (int j=0;j<side;j++) for (int i=0;i<side;i++) {
        int t=j*side+i;
        direct[(oz+j)*m->w+ox+i]=sr_loss(blocked[t],total[t]);
    }
}
static void sr_visibility(sr_map *m) {
    int side=32768/m->step;
    uint8_t *direct=calloc((size_t)m->w,m->h),*hit=malloc((size_t)side*side);
    float *light=malloc(2u*side*side*sizeof *light);
    if (!direct||!hit||!light) {
        fprintf(stderr,"[surface] No shadow workspace, keeping contact only\n");
        goto done;
    }
    for (int j=0;j<4*sl.H;j++) for (int i=0;i<m->blocks;i++)
        sr_receive(m,m->ox+i*32768,m->oz+j*32768,m->floor[j*m->blocks+i],
                   side,hit,light,light+side*side,direct);
    /* Narrow coverage filter on direct shadows only. Finish across block
     * boundaries to avoid introducing a seam at each receiver edge. */
    for (int z=1;z<m->h-1;z++) for (int x=1;x<m->w-1;x++) {
        int k=z*m->w+x,w=m->w;
        const uint8_t *p=direct+k;
        int alpha=(4*p[0]+2*(p[1]+p[-1]+p[w]+p[-w])+
                   p[w-1]+p[w+1]+p[-w-1]+p[-w+1]+8)/16;
        m->mask[k]=sr_combine(m->mask[k],(uint8_t)alpha);
    }
done:
    free(light);free(hit);free(direct);
}

static void sr_bake(void) {
    gp_render_surface_mask(NULL,0,0,0,0,0);
    if(sl.ground_disabled||sl.ground_mode==SL_GROUND_ORIGINAL||
       sl.W>SR_MAX_CELLS||sl.H>SR_MAX_CELLS)return;
    int step=128;
    while(131072/step*(sl.W>sl.H?sl.W:sl.H)>SR_DIM)step*=2;
    sr_map m={.w=sl.W*(131072/step),.h=sl.H*(131072/step),.step=step,
              .ox=sl.ox*131072,.oz=sl.oz*131072,.blocks=sl.W*4};
    m.mask=calloc((size_t)m.w*m.h,1);
    m.floor=calloc((size_t)16*sl.W*sl.H,sizeof *m.floor);
    if(!m.mask||!m.floor){fprintf(stderr,"[surface] Shadow map allocation failed, retaining Middle\n");goto done;}
    /* Heights first, so a cast never depends on cell traversal order. */
    for(int pass=0;pass<2;pass++)for(int cz=0;cz<sl.H;cz++)for(int cx=0;cx<sl.W;cx++){
        uint32_t e=cell_entry(cx,cz);
        int type=r8(e),a=(int8_t)r8(e+1),r=a&3;
        int x=m.ox+cx*131072+65536,z=m.oz+cz*131072+65536,y=(a>>2)*2048;
        if(pass)sr_instances(&m,0,type,x,y,z,r);
        uint32_t grid=r32(sl.M+0x18)+32u*type;
        for(int i=0;i<16;i++){
            int32_t u,w;
            sub_centre(i,r,&u,&w);
            int b=(int8_t)r8(grid+2*i+1),h=y+(b>>2)*2048;
            if(pass)sr_instances(&m,1,r8(grid+2*i),x+u,h,z+w,(b+r)&3);
            else m.floor[((z+w-m.oz)>>15)*m.blocks+((x+u-m.ox)>>15)]=h;
        }
    }
    if (m.buildings) sr_visibility(&m);
    fprintf(stderr,"[surface] Ground shadow map %dx%d pitch %d, %u models, %u bases, %u blockers, %u triangles\n",
            m.w,m.h,step,m.models,m.grounded,m.casters,m.triangles);
    if(m.grounded)gp_render_surface_mask(m.mask,m.w,m.h,m.ox,m.oz,step);
done:
    sr_free_buildings(m.buildings);
    free(m.floor);
    free(m.mask);
}
