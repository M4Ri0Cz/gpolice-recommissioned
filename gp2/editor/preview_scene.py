"""PAL world framing and unlit sky / field geometry for the combined editing view."""
import math
import numpy as np
from functools import lru_cache
from preview_lighting import surfaces

UNIT = 16384


@lru_cache(maxsize=160)
def pc_prop(k,rid,yaw,city):
    """Use the PAL conversion's quantised UVs, normals and lighting on PC scenery."""
    from assets import first_frame,model,normal
    from world_assets import outdoor_light
    from space_assets import surface_modulation,rotation
    from collections import defaultdict
    vertices,scale,faces=model(k,rid)
    coords=np.asarray(vertices,dtype="f4")*(scale/(256*UNIT))
    groups=defaultdict(list)
    matrix=rotation(yaw,0,0)
    for ids,mat,uv,col in faces:
        n=(*normal([vertices[i] for i in ids]),mat is not None)
        shade=outdoor_light(n,yaw) if city else surface_modulation(n,matrix)/128
        if mat is not None:
            w,h=k.texture(first_frame(k,mat))[:2]
            uv=[(max(0,min(255,round(q*d)))+.5)/d for q,d in zip(uv,[w,h]*len(ids))]
            rgb=[shade]*3
        else:
            rgb=[min(1.,x*4/255)*shade for x in col]
        for i in (0,1,2,0,2,3)[:3*(len(ids)-2)]:
            groups[mat].append([*coords[ids[i]],*uv[i*2:i*2+2],*rgb])
    return {mat:np.asarray(rows,dtype="f4") for mat,rows in groups.items()}


def frustum(values,city,width,height,black):
    # Keep the non-centred optical axis and PAL vertical pixel aspect from render.cpp.
    angle=values["Camera.FOVDegrees"]
    original=160/250 if city else 256/425
    factor=1 if angle=="original" else math.tan(math.radians(int(angle))/2)/original
    extend=max(1.,.75*width/height)
    near=512 if city else 32
    far=(black*131072+109999)//110000 if city else 20000000
    vertical=250 if city else 425*2968/4096
    ox,oy=(0,2/126) if city else (-9/256/extend,1/126)
    matrix=np.array([[1/(factor*original*extend),0,ox,0],
                     [0,vertical/(126*factor),oy,0],
                     [0,0,-(far+near)/(far-near),-2*near*far/((far-near)*UNIT)],
                     [0,0,-1,0]])
    return matrix,factor


def gradient(pitch,altitude,sky,factor):
    # urban_sky.hpp, with no roll in the editor camera.
    angle=round(pitch*65536/math.tau)
    end=128+(angle*256/10486/factor if factor>1 else int(angle*256/10486))
    top=min(0.,end-200/max(factor,1))
    bottom=1 if end<0 else min(end,256)
    fade=max(0,256-(max(0,int(altitude))//5000*10)*256//500)
    colour=[(c*fade//256)/255 for c in sky]
    return 1-2*top/252,1-2*bottom/252,colour


@lru_cache(maxsize=64)
def field_data(k,kind):
    groups,_=surfaces(k,2267 if kind=="lid" else kind)
    result={}
    for mat,vertices in groups.items():
        buf=np.asarray(vertices,dtype="f4").copy()
        buf[:,:3]/=UNIT
        if mat!=-1:
            # PAL IMG ABR3 is quarter-source additive (render.cpp, set_material).
            from assets import first_frame
            from media import u16,u32
            descriptor=k.get(first_frame(k,mat))
            if u16(k.get(u32(descriptor,20)),6)&0x400:
                buf[:,5:]*=.25
        if kind=="lid":
            buf[:,2]=buf[:,1]
            buf[:,1]=0
        result[None if mat==-1 else mat]=buf
    return result


def fields(view,black):
    # A static preview has closed gates. Openings and occupancy belong to simulation.
    host=view.host
    r=host.region()
    eye=view.eye*UNIT
    low=(r.x+131072,0,r.z+131072)
    high=(r.x+(r.columns-1)*131072,r.ceiling,r.z+(r.rows-1)*131072)
    clip=(black*131072+109999)//110000
    def centres(axis):
        first=max(low[axis]+32768, int(eye[axis])-clip-32768)
        last=min(high[axis]-1,int(eye[axis])+clip+32768)
        begin=((first-32768+65535)//65536)*65536+32768
        return range(begin,last+1,65536)
    if host.k.game!="gp2" or 2267 not in host.k.binding:
        return
    for side in range(4):
        axis=2 if side%2==0 else 0
        across=2-axis
        plane=high[axis] if side<2 else low[axis]
        distance=(plane-eye[axis])*(1 if side<2 else -1)
        if abs(distance)>=clip:continue
        def pos(u,y):
            return (u/UNIT,y/UNIT,plane/UNIT) if axis==2 else (plane/UNIT,y/UNIT,u/UNIT)
        for key,g in host.scene.items():
            if (key.startswith("@"+str(host.region_id)+"/gate/") and g["yaw"]==side*16384):
                t=g["x" if across==0 else "z"]
                y=(g["y"] & ~3)|1
                yield 2267,pos(t,y+0x5800),side*math.pi/2
                yield 2271,pos(t,y+0x2ce7),side*math.pi/2
        if distance>0:
            for tangent in centres(across):
                for height in centres(1):
                    yield 2267,pos(tangent,height),side*math.pi/2
    if 0<high[1]-eye[1]<clip:
        for x in centres(0):
            for z in centres(2):
                yield "lid",(x/UNIT,high[1]/UNIT,z/UNIT),0


def draw_fields(view,black,fade):
    import ctypes as C
    g=view.gl
    # Additive, depth-tested and depth-write disabled. Preserve the underlying face ID.
    blend=g.IsEnabled(0x0BE2)
    factors=[]
    for name in (0x80C9,0x80C8,0x80CB,0x80CA):
        value=C.c_int()
        g.GetIntegerv(name,C.byref(value))
        factors.append(value.value)
    g.Enablei(0x0BE2,0)
    g.BlendFuncSeparate(1,1,0,1)
    g.DepthMask(0)
    if view.surface_pass:g.ColorMaski(2,0,0,0,0)
    try:
        g.Uniform2f(view.shader["fogRange"],(black*75000//110000)/UNIT,black/UNIT)
        for shape,pos,angle in fields(view,black):
            view.draw_mesh(view.host.k,"field",shape,pos,angle)
    finally:
        g.Uniform2f(view.shader["fogRange"],fade/UNIT,black/UNIT)
        if view.surface_pass:g.ColorMaski(2,1,1,1,1)
        g.DepthMask(1)
        g.BlendFuncSeparate(*factors)
        if not blend:g.Disablei(0x0BE2,0)
        g.BindVertexArray(0)
