"""Depth-tested textured editor camera. Geometry is resolved from the saved kit references."""
from collections import defaultdict
import ctypes as C
from ctypes.util import find_library
from functools import lru_cache
import math
import struct
import time
import numpy as np
import view_units as ui
from assets import model
from media import CELL,resolve,u16,u32,decode_texture
from orbital import layout, sector_at, sky_kits, sky_scene
from terrain import display_cell,view_cell
from world_assets import COMPACT_GROUND,COMPACT_LOD
from space_assets import rotation
from preview_lighting import detail_chain, lit_batches, orbital_level, sequence
from world_assets import instance_lamps, placements, rotate
from terrain import preview_grid
from types import SimpleNamespace
from graphics import ANIMATION
import preview_scene
from preview_graphics import Preview, view_rect, projection, flight_range, furthest_footprint, flight_far_plane

UNIT=16384.
VERT='''#version 150
in vec3 position;
in vec2 uv;
in vec3 tint;
uniform mat4 camera;
uniform vec2 starCanvas;
uniform vec4 pose;
uniform vec2 turn;
out vec2 texCoord;
out vec3 color;
out float depth;
out vec3 scenePosition;
void main() {
    vec3 p=vec3(turn.x*position.x+turn.y*position.z,position.y,
                -turn.y*position.x+turn.x*position.z)+pose.xyz;
    gl_Position=camera*vec4(p,1.0);
    texCoord=uv; color=tint; depth=gl_Position.w; scenePosition=p;
    if(starCanvas.x>0.0 && gl_Position.w>0.0){
        vec2 halfSize=starCanvas*vec2(0.5,-0.5);
        vec2 centre=vec2(256.0,126.0);
        vec2 corner=floor(centre+gl_Position.xy/gl_Position.w*halfSize)+uv;
        gl_Position=vec4((corner-centre)/halfSize,0.0,1.0);
        texCoord=vec2(0.5);
    }
}
'''
FRAG='''#version 150
uniform sampler2D material;
uniform vec3 haze;
uniform bool background;
uniform vec3 gradientTint;
uniform vec2 coverage;
uniform vec2 fogRange;
uniform vec4 atmosphere;
uniform vec3 eye;
uniform vec4 walls;
uniform float footprint;
float planeExit(float gap,float d){return gap>0.0?gap/max(d,1e-6):1e30;}
float domeExit(vec3 d){
    return min(min(planeExit(d.x<0.0?-walls.x:walls.y,abs(d.x)),
                   planeExit(d.z<0.0?-walls.z:walls.w,abs(d.z))),
               d.y>0.0?planeExit(atmosphere.w/.4-eye.y,d.y):1e30);
}
uniform bool radial;
in vec3 scenePosition;
float integral(float y){
    float t=max(0.0,y-atmosphere.w);
    return t<atmosphere.w?t*t/(2.0*atmosphere.w):t-.5*atmosphere.w;
}
uniform vec4 selectionColor;
in vec2 texCoord;
in vec3 color;
in float depth;
uniform sampler2D emissionMask;
out vec4 pixel;
out vec4 emission;
#ifdef SURFACE
out vec4 provenance;
uniform int drawNumber;
uniform int frameNumber;
#endif
void main(){
#ifdef SURFACE
    provenance=vec4(0.0);
#endif
    emission=vec4(0.0);
    vec4 tex=texture(material,texCoord);
    if(tex.a<coverage.x || tex.a<=coverage.y) discard;
    if(selectionColor.a>0.5){pixel=selectionColor;return;}
    if(selectionColor.a<0.0 && mod(floor(gl_FragCoord.x)+floor(gl_FragCoord.y),4.0)==0.0)discard;
    if(background){pixel=vec4(tex.rgb*color*gradientTint,1.0);return;}
    float len=length(scenePosition-eye);
    float dist=radial?len:depth;
    float fade=clamp((dist-fogRange.x)/(fogRange.y-fogRange.x),0.0,1.0);
    if(footprint>0.0)fade=smoothstep(0.0,1.0,fade);
    vec3 lit=tex.rgb*color;
    float peak=max(tex.r,max(tex.g,tex.b));
    vec3 glow=lit*smoothstep(0.016,0.12,peak)*texture(emissionMask,texCoord).r*(1.0-fade);
    vec3 farColour=haze;
    if(atmosphere.w>0.0 && footprint>0.0){
        vec3 ray=(scenePosition-eye)/max(len,0.0001);
        float horizon=min(512.0,domeExit(ray));
        vec2 path=vec2(min(len,horizon),horizon);
        vec2 dy=ray.y*path;
        vec2 mean=vec2(clamp((eye.y-atmosphere.w)/atmosphere.w,0.0,1.0));
        for(int i=0;i<2;i++)if(abs(dy[i])>.0001)
            mean[i]=(integral(eye.y+dy[i])-integral(eye.y))/dy[i];
        vec2 transmission=exp(-clamp(mean,0.0,1.0)*path*min(1.0/16.0,2.25/footprint)
                              -3.0*(path/footprint)*(path/footprint));
        glow*=transmission.x;
        lit=mix(atmosphere.rgb,lit,transmission.x);
        farColour=atmosphere.rgb*(1.0-transmission.y);
    }else if(atmosphere.w>0.0){
        float dy=scenePosition.y-eye.y;
        float mean=abs(dy)<0.0001?clamp((eye.y-atmosphere.w)/atmosphere.w,0.0,1.0):(integral(scenePosition.y)-integral(eye.y))/dy;
        float transmission=exp(-mean*len/16.0);
        glow*=transmission;
        lit=mix(atmosphere.rgb,lit,transmission);
        float distance=max(len,fogRange.y);
        float endY=eye.y+dy*distance/max(len,0.0001);
        float farMean=abs(dy)<0.0001?mean:(integral(endY)-integral(eye.y))/(endY-eye.y);
        farColour=atmosphere.rgb*(1.0-exp(-farMean*distance/16.0));
    }
    if(selectionColor.a<0.0)lit=mix(lit,vec3(.2,.8,1.),.46);
    pixel=vec4(mix(lit,farColour,fade),1.0);
    emission=vec4(glow,1.0);
#ifdef SURFACE
    int face=gl_PrimitiveID+1;
    int stamp=1+((frameNumber*4099 ^ drawNumber*257 ^ face) & 8388607);
    float reason=tex.a<0.99999 ? -1.0 : fade>=1.0 ? -2.0 : float(stamp);
    provenance=vec4(float(drawNumber),float(face),gl_FragCoord.z,reason);
#endif
}
'''


class GL:
    def __init__(self, lookup=None):
        self.lib=None if lookup else C.CDLL(find_library("GL"));u=C.c_uint;i=C.c_int;v=C.c_void_p;f=C.c_float
        specs={"GetError":(u,), "DepthMask":(None,C.c_ubyte),"BlendFuncSeparate":(None,u,u,u,u),
               "Enablei":(None,u,u),"Disablei":(None,u,u),"ColorMaski":(None,u,C.c_ubyte,C.c_ubyte,C.c_ubyte,C.c_ubyte), "TexSubImage2D":(None,u,i,i,i,i,i,u,u,v),
               "BindFragDataLocation":(None,u,u,C.c_char_p),"ActiveTexture":(None,u),
               "GetIntegerv":(None,u,v),"GetStringi":(C.c_char_p,u,u),"PixelStorei":(None,u,i),
               "Scissor":(None,i,i,i,i),"ClearBufferfv":(None,u,i,v),
               "CreateShader":(u,u),"ShaderSource":(None,u,i,C.POINTER(C.c_char_p),v),
               "CompileShader":(None,u),"GetShaderiv":(None,u,u,C.POINTER(i)),"GetShaderInfoLog":(None,u,i,v,v),
               "CreateProgram":(u,),"AttachShader":(None,u,u),"LinkProgram":(None,u),
               "GetProgramiv":(None,u,u,C.POINTER(i)),"GetProgramInfoLog":(None,u,i,v,v),"UseProgram":(None,u),
               "DeleteShader":(None,u),"DeleteProgram":(None,u),
               "GetAttribLocation":(i,u,C.c_char_p),"GetUniformLocation":(i,u,C.c_char_p),
               "Uniform1i":(None,i,i),"Uniform1f":(None,i,f),"UniformMatrix4fv":(None,i,i,C.c_ubyte,v),"Uniform4f":(None,i,f,f,f,f),"Uniform3f":(None,i,f,f,f),
               "Uniform2f":(None,i,f,f),"GenBuffers":(None,i,C.POINTER(u)),"BindBuffer":(None,u,u),
               "BufferData":(None,u,C.c_ssize_t,v,u),"BindVertexArray":(None,u),"GenVertexArrays":(None,i,C.POINTER(u)),
               "VertexAttribPointer":(None,u,i,u,C.c_ubyte,i,v),"EnableVertexAttribArray":(None,u),
               "GenTextures":(None,i,C.POINTER(u)),"BindTexture":(None,u,u),"TexParameteri":(None,u,u,i),
               "TexImage2D":(None,u,i,i,i,i,i,u,u,v),"GenerateMipmap":(None,u),
               "Enable":(None,u),"Disable":(None,u),"ClearColor":(None,f,f,f,f),"Clear":(None,u),
               "Viewport":(None,i,i,i,i),"DrawArrays":(None,u,i,i),"LineWidth":(None,f),
               "IsEnabled":(C.c_ubyte,u),"ReadPixels":(None,i,i,i,i,u,u,v)}
        for n in ("Buffers","VertexArrays","Textures"):specs["Delete"+n]=(None,i,C.POINTER(u))
        for name,(ret,*args) in specs.items():
            if lookup:
                address = lookup(("gl"+name).encode())
                if not address:
                    raise RuntimeError(f"OpenGL function gl{name} unavailable")
                fn = C.CFUNCTYPE(ret, *args)(int(address))
            else:
                fn = getattr(self.lib,"gl"+name)
                fn.argtypes, fn.restype = args, ret
            setattr(self, name, fn)
    def name(self,kind):
        v=C.c_uint();getattr(self,"Gen"+kind)(1,C.byref(v));return v.value
    def program(self, fragment=FRAG, *, surface=False, vertex=VERT):
        p=self.CreateProgram()
        for kind,source in ((0x8b31,vertex),(0x8b30,fragment)):
            s=self.CreateShader(kind);string=C.c_char_p(source.encode());self.ShaderSource(s,1,C.byref(string),None)
            self.CompileShader(s);ok=C.c_int();self.GetShaderiv(s,0x8b81,C.byref(ok))
            if not ok.value:
                log=C.create_string_buffer(1024);self.GetShaderInfoLog(s,1024,None,log);raise ValueError(log.value.decode())
            self.AttachShader(p,s);self.DeleteShader(s)
        self.BindFragDataLocation(p,0,b"pixel")
        self.BindFragDataLocation(p,1,b"emission")
        if surface:self.BindFragDataLocation(p,2,b"provenance")
        self.LinkProgram(p);ok=C.c_int();self.GetProgramiv(p,0x8b82,C.byref(ok))
        if not ok.value:raise ValueError("OpenGL could not link the GPed viewport shader")
        return p


@lru_cache(maxsize=1600)
def batches(k,rid):
    raw=k.get(rid);result=defaultdict(list)
    if k.game=="gp2":
        return {} if u16(raw,0)==COMPACT_LOD else lit_batches(k,rid)
    verts,scale,faces=model(k,rid)
    coords=np.asarray(verts,dtype=np.float32)*(scale/(256*UNIT))
    for ids,mat,uv,col in faces:
        idx=list(ids);v=coords[idx];normal=np.cross(v[1]-v[0],v[2]-v[0]);length=np.linalg.norm(normal)
        light=.68+.32*abs(float(np.dot(normal,[-.36,.82,-.44]))/length) if length else .85
        if mat is not None:rgb=[light]*3
        else:rgb=[min(1,x/63)*light for x in col]
        corners=[[*pt,*uv[2*i:2*i+2],*rgb] for i,pt in enumerate(v)]
        for n in ((0,1,2),(0,2,3))[:len(idx)-2]:result[mat].extend(corners[j] for j in n)
    return {mat:np.array(rows,dtype=np.float32) for mat,rows in result.items()}


@lru_cache(maxsize=24)
def sky_batches(k, layer):
    from space_assets import bake_space_mesh
    from world_assets import mesh_faces
    if layer == "gradient":
        return {None:np.asarray([[x,y,0,0,0,t,t,t] for x,y,t in
                ((-1,1,1),(-1,-1,0),(1,-1,0),(-1,1,1),(1,-1,0),(1,1,1))],dtype="f4")}
    scene = sky_scene(k)
    if layer in ("stars","pal-stars"):
        vertices = np.zeros((len(scene.stars),8),dtype="f4")
        values = np.array(scene.stars)
        vertices[:,:3] = values[:,:3]/UNIT
        vertices[:,5:] = values[:,3:]/255
        if layer=="pal-stars":
            vertices=vertices.repeat(6,axis=0)
            vertices[:,3:5]=np.tile(((0,0),(1,0),(1,1),(0,0),(1,1),(0,1)),(len(values),1))
        return {None:vertices}
    pieces = [item for item in scene.background if item.mode == layer]
    models = {}
    for item in pieces:
        rid = item.model
        data = k.get(rid)
        offsets = k.reloc(rid)
        textures = {u32(data,off):k.texture(u32(data,off)) for off in offsets}
        models[rid], _ = mesh_faces(data,set(offsets),(),textures)
    output = {}
    for material, packed in bake_space_mesh(pieces,models).items():
        vertices = np.array(packed,dtype="f4").reshape(-1,8)
        vertices[:,:3] /= UNIT
        output[None if material == -1 else material] = vertices
    return output


def block_centre(region, index):
    return (region.x + (index % region.columns) * CELL + CELL // 2,
            region.z + (region.rows - 1 - index // region.columns) * CELL + CELL // 2)


@lru_cache(maxsize=140)
def block_contents(kit, tile, detail):
    """The model placements and lighting records used by all city views."""
    cell = SimpleNamespace(x=0, z=0, columns=1, rows=1, cells=bytes((tile, 0)))
    lamps, levels = [], {}
    stamps = tuple(placements(preview_grid(kit, tile, detail), region=cell,
                              lamps=lamps, placement_levels=levels))
    return stamps, tuple(row[2] for row in lamps), levels


@lru_cache(maxsize=140)
def block_lighting(k, tile, detail, extra):
    """Resolve the same two native light slots for each stamp, in draw order."""
    stamps, lamps, levels = block_contents(k, tile, detail)
    sources = lamps + extra
    result = []
    for stamp in stamps:
        rid, (x, y, z, yaw) = stamp
        try:
            if k.game == "gp2":
                data = k.get(rid)
                if u16(data, 0) == COMPACT_LOD:
                    result.append(())
                    continue
                pavement = u16(data, 0) == COMPACT_GROUND
                flat = levels.get(stamp, (0,))[0] == 0x30 and u16(data, 2) >= 2000
            elif k.game == "gp1" and sources:
                pavement = flat = False
            else:
                result.append(())
                continue
            slots = instance_lamps(sources, int(x), int(y), int(z), pavement, flat)
            result.append(slots)
        except (ValueError, KeyError, IndexError, struct.error):
            result.append(None)
    return tuple(result)


@lru_cache(maxsize=1024)
def placed_part(k, rid, pose, slots):
    """Read-only transformed vertices. A lamp can change just one part of a block."""
    x, y, z, yaw = pose
    if k.game == "gp2" and slots:
        src = lit_batches(k, rid, rotation(yaw, 0, 0), slots)
    else:
        src = batches(k, rid)
        if k.game == "gp1" and any(row[0] for row in slots):
            rot=np.array(rotation(yaw,0,0)).reshape(3,3)/16384
            lit={}
            for mat,buf in src.items():
                tris=buf[:,:3].reshape(-1,3,3)
                normals=np.cross(tris[:,1]-tris[:,0],tris[:,2]-tris[:,0])@rot
                normals/=np.maximum(1e-9,np.linalg.norm(normals,axis=1,keepdims=True))
                tint=np.zeros((len(tris),3))
                for strength,_,colour,*normal in slots:
                    beam=np.maximum(0,-(normals@normal)/16384)
                    rgb=np.array([(colour>>10)&31,(colour>>5)&31,colour&31])/31
                    tint+=beam[:,None]*rgb*strength/255
                lit[mat]=buf.copy()
                lit[mat][:,5:8]*=1+np.repeat(tint,3,axis=0)
            src=lit
    a=yaw*math.tau/65536;c=math.cos(a);s=math.sin(a)
    out = {}
    for mat,buf in src.items():
        v=buf.copy();v[:,0]=buf[:,0]*c+buf[:,2]*s+x/UNIT-4;v[:,2]=buf[:,2]*c-buf[:,0]*s+z/UNIT-4
        v[:,1]+=y/UNIT;out[mat]=v
    return out


@lru_cache(maxsize=140)
def lit_block(k, variant):
    tile, detail, turn, lighting = variant
    stamps, _, _ = block_contents(k, tile, detail)
    out = defaultdict(list)
    for (rid, pose), slots in zip(stamps, lighting):
        if slots is None:
            continue
        try:
            for mat, buf in placed_part(k, rid, pose, slots).items():
                out[mat].append(buf)
        except (ValueError, KeyError, IndexError, struct.error):
            continue
    return {mat:np.concatenate(parts) for mat,parts in out.items()}


def block_mesh(k, variant):
    tile, detail, turn, extra = variant
    return lit_block(k, (tile, detail, turn, block_lighting(k, tile, detail, extra)))


def block_bounds(parts, turn):
    """A box for each material batch, in the same quarter turn as the vertex shader."""
    # Include overhanging geometry. A coarse cell boundary would cut through it.
    bounds = []
    for data in parts.values():
        if not len(data):
            bounds.append((0,)*6)
            continue
        xyz = data[:, :3]
        lo, hi = xyz.min(axis=0), xyz.max(axis=0)
        for _ in range(turn % 4):
            lo, hi = (lo[2], lo[1], -hi[0]), (hi[2], hi[1], -lo[0])
        bounds.append((*lo, *hi))
    return np.asarray(bounds, dtype=float).reshape(-1, 6)


def clip_sides(matrix):
    """Support coefficients of the four side planes in world coordinates."""
    # The matrix passed to GL has 32-bit entries. Keep uncertain boundary
    # cases for hardware clipping, including cancellation at large origins.
    m = matrix.astype("f4").astype(float)
    sides = m[3] + np.array([m[0], -m[0], m[1], -m[1]])
    normal = sides[:, :3]
    support = np.vstack((normal.clip(max=0).T, normal.clip(min=0).T))
    error = 32 * np.finfo("f4").eps * np.abs(m).sum(axis=0)
    return sides, support, error, np.tile(error[:3], 2)


class PerspectiveView:
    fragment = FRAG
    surface_pass = None

    def init_camera(self, host):
        self.host=host
        self.keys=set();self.drag=None;self.gl=None;self.failure=None;self.preview=None
        self.eye=np.zeros(3);self.yaw=0.;self.pitch=-.12;self.gpu={};self.tex={};self.vertexarrays=[];self.buffers=[]
        self.started=self.last=time.monotonic();self.next_material_change=None
        self.block_boxes = {}
        from native_view import Live
        self.live = Live(self)

    def frame(self,key=None):
        h=self.host
        self.frame_object(h.scene.get(key) or h.scene.get("player"))
    def frame_object(self,o):
        if not o:return
        self.yaw=o["yaw"]*math.tau/65536+.43;self.pitch=-.72
        pos=np.array([o[a] for a in "xyz"])/UNIT
        self.eye=pos+[-math.sin(self.yaw)*7.8,7.8,-math.cos(self.yaw)*7.8]
        self.queue_render()
    def setup(self,*_):
        self.make_current()
        if self.get_error():
            self.failure = str(self.get_error())
            self.host.notice(self.failure)
            return
        try:
            self.failure=None
            g=self.gl=GL(getattr(self,"lookup",None));self.preview=Preview(g);self.program=g.program(self.fragment);self.shader={k:g.GetAttribLocation(self.program,k.encode()) for k in ("position","uv","tint")}
            self.shader.update({k:g.GetUniformLocation(self.program,k.encode()) for k in ("camera","turn","pose","haze","background","fogRange","atmosphere","footprint","walls","eye","radial","selectionColor","coverage","gradientTint","starCanvas")})
            g.UseProgram(self.program)
            g.Uniform1i(g.GetUniformLocation(self.program,b"emissionMask"),1)
            g.UseProgram(0)
        except Exception as e:self.failure=str(e);self.host.notice("Perspective: "+str(e))
    def apply_graphics(self):
        if self.preview:self.preview.options=None
        self.queue_render()
    def texture_names(self):
        return [name for pair in self.tex.values() for name in pair]
    def release_meshes(self):
        # Drop the Python handles even if the context was already lost.
        if not self.get_error():
            for kind, ids in (("Buffers", self.buffers), ("Textures", self.texture_names()),
                              ("VertexArrays", self.vertexarrays)):
                if ids:
                    getattr(self.gl, "Delete"+kind)(len(ids), (C.c_uint*len(ids))(*ids))
        self.gpu.clear()
        self.block_boxes.clear()
        self.tex.clear()
        self.buffers.clear()
        self.vertexarrays.clear()

    def cleanup(self,*_):
        self.live.close()
        if not self.gl:return
        self.make_current()
        if self.live.presenter and not self.get_error():
            self.live.presenter.close()
        self.live.presenter = None
        if not self.get_error():
            if self.preview:self.preview.close()
            if hasattr(self,"program"):self.gl.DeleteProgram(self.program)
        self.release_meshes()
        self.gl = None
    def texture(self,k,mat):
        # Mapping the destination material here keeps editor and package in sync.
        # A damaged ATX table falls back to its stored slot for this frame.
        try:timeline=sequence(k,mat)
        except (ValueError,KeyError,struct.error):timeline=None
        if timeline:
            period,frames=timeline
            slot = self.material_clock // period
            step = ANIMATION[self.host.graphics["Graphics.AnimatedTextures"]] if self.host.p["version"]>=2 else 1
            index = slot % len(frames)
            mat = frames[index-index%step if step else 0]
            if step and len(frames) > step:
                # Repeated slots hold one texture. Wake only on a real change,
                # preserving absolute phase and the truncated last step.
                delta = min(step - index % step, len(frames) - index)
                while delta < len(frames):
                    n = (index + delta) % len(frames)
                    if frames[n] != mat:
                        break
                    delta += min(step, len(frames) - n)
                if delta < len(frames):
                    change = (slot + delta) * period
                    if self.next_material_change is None or change < self.next_material_change:
                        self.next_material_change = change
        if k==self.host.k and str(mat) in self.host.p["textures"]:k,mat=resolve(self.host.p["textures"][str(mat)],"TEX")
        key=(k,mat)
        if key not in self.tex:
            if mat is None:
                w,h,rgba,indices=1,1,b"\xff"*4,None
            elif self.preview.gamma:
                w,h,rgba,indices=decode_texture(k,mat,k.group,with_indices=True)
            else:
                w,h,rgba=k.texture(mat);indices=None
            self.tex[key]=self.preview.upload(mat,w,h,rgba,indices)
        return self.tex[key]
    def project_texture(self,key):
        cache_key = ("project",key)
        if cache_key not in self.tex:
            import paint,stills
            try:
                item,data=paint.original(self.host.p,key)
                w,h,rgba,indices=stills.product(data,item["meta"]).pixels
            except (OSError,ValueError) as exc:
                self.host.notice(f"Project texture unavailable · {exc}")
                w,h,rgba,indices=1,1,b"\xff\x00\xff\xff",None
            self.tex[cache_key]=self.preview.upload(65535,w,h,rgba,indices)
        return self.tex[cache_key]

    def upload(self,k,typ,rid):
        key=k,typ,rid
        if key not in self.gpu:
            g=self.gl;parts=[]
            if typ=="field":
                src=preview_scene.field_data(k,rid)
            elif typ=="paint":
                import paint
                asset,settings,yaw,city=rid
                number=resolve(asset,"SHP")[1]
                src=preview_scene.pc_prop(k,number,yaw,city) if k.game=="gp1" else batches(k,number)
                if settings:
                    src=paint.batches(asset,dict(settings),src)
            else:
                try:
                    src=lit_batches(k,*rid) if typ=="orbital" else {"block":lit_block,"sky":sky_batches,"shape":batches}[typ](k,rid)
                except (KeyError,ValueError,struct.error,IndexError):src={}
            for mat,data in src.items():
                vao=g.name("VertexArrays");vbo=g.name("Buffers");self.vertexarrays.append(vao);self.buffers.append(vbo)
                g.BindVertexArray(vao);g.BindBuffer(0x8892,vbo);g.BufferData(0x8892,data.nbytes,data.ctypes.data,0x88e4)
                for name,n,offset in (("position",3,0),("uv",2,12),("tint",3,20)):
                    i=self.shader[name];g.EnableVertexAttribArray(i);g.VertexAttribPointer(i,n,0x1406,0,32,offset)
                parts.append((mat,vao,len(data)))
            if typ == "block" and parts:
                self.block_boxes[key] = block_bounds(src, rid[2])
            self.gpu[key]=parts
        return self.gpu[key]
    def draw_mesh(self,k,typ,id,pos,angle, *, clip=None, owner=None):
        g=self.gl;g.Uniform4f(self.shader["pose"],*pos,0);g.Uniform2f(self.shader["turn"],math.cos(angle),math.sin(angle))
        if typ == "block":
            # Nearby lamps may miss every stamp or lose both slots. In that
            # case the geometry, colour and ID passes share the existing VAOs.
            tile, detail, turn, extra = id
            try:
                id = tile, detail, turn, block_lighting(k, tile, detail, extra)
            except (KeyError, ValueError, struct.error, IndexError):
                return
        parts = self.upload(k,typ,id)
        if clip is not None and parts:
            # Reject only batches entirely outside one plane. Use the same
            # test for the colour and ID passes, retaining submission order.
            boxes = self.block_boxes[k,typ,id]
            planes, support, error, box_error = clip
            offset = planes[:, :3] @ pos + planes[:, 3]
            margin = error[3] + error[:3] @ np.abs(pos) + np.abs(boxes) @ box_error
            outside = (boxes @ support + offset < -margin[:, None]).any(axis=1)
            parts = (part for part, skip in zip(parts, outside) if not skip)
        for mat,vao,n in parts:
            project_id=None
            mesh,kind=id,typ
            if typ=="paint":
                kind="shape"
                mesh=resolve(id[0],"SHP")[1]
                if isinstance(mat,tuple):
                    mat,face,project_id=mat
                    mesh=mesh,face
            if self.surface_pass and typ!="field":
                self.surface_pass.submit(owner,k,kind,mesh,mat,n)
            material,mask=self.project_texture(project_id) if project_id else self.texture(k,mat)
            g.ActiveTexture(0x84c1);g.BindTexture(3553,mask)
            g.ActiveTexture(0x84c0);g.BindTexture(3553,material);g.BindVertexArray(vao);g.DrawArrays(0 if typ=="sky" and id=="stars" else 4,0,n)
    def camera_matrix(self,matrix):
        data=np.ascontiguousarray(matrix.T,dtype="f4")
        self.gl.UniformMatrix4fv(self.shader["camera"],1,0,data.ctypes.data)
    def draw_compound(self,k,o,owner=None):
        raw=k.get(o["resource"])
        transform=np.eye(4);transform[:3,:3]=np.array(rotation(o["yaw"],o["pitch"],o["roll"])).reshape(3,3).T/16384.
        transform[:3,3]=[o[a]/UNIT for a in "xyz"]
        self.camera_matrix(self.matrix@transform)
        level=None
        for i in range(u32(raw,4)):
            primary,alternate,x,y,z,flags=struct.unpack_from("<II3iI",raw,8+i*24)
            rid=alternate if flags&1 else primary
            if not rid:continue
            try:chain=detail_chain(k,rid)
            except (ValueError,KeyError,struct.error):continue
            if i==0 or level is None:
                anchor=transform@np.array([x/UNIT,y/UNIT,z/UNIT,1])
                level=0 if self.host.graphics["Graphics.FullDetail"]=="true" else orbital_level(chain,(anchor[:3]-self.eye)*UNIT)
            if level<len(chain):
                pose=rotation(o["yaw"],o["pitch"],o["roll"])
                self.draw_mesh(k,"orbital",(chain[level][0],pose),(x/UNIT,y/UNIT,z/UNIT),0,owner=owner)
        self.camera_matrix(self.matrix)
    def draw_sky(self,k,proj,view):
        """Draw the background and stars of the sector containing the camera."""
        h=self.host;g=self.gl
        try:
            point = dict(zip("xyz",self.eye*UNIT))
            index = sector_at(k,point,h.p)
            row = layout(k,h.p)[index] if index is not None else None
            donor = sky_kits()[row["background"]] if row else k
            stars = sky_kits()[row["stars"]] if row else k
        except (ValueError,KeyError,OSError,struct.error):return
        centred = view.copy()
        centred[:3,3] = 0
        self.camera_matrix(proj @ centred)
        g.Disable(0xb71)
        g.Uniform1i(self.shader["background"],1)
        try:
            if h.p["version"]>=2:
                _,_,w,height=self.view_bounds
                g.Uniform2f(self.shader["starCanvas"],512*max(1.,.75*w/height),252)
                self.draw_mesh(stars,"sky","pal-stars",(0,0,0),0)
                g.Uniform2f(self.shader["starCanvas"],0,0)
            else:self.draw_mesh(stars,"sky","stars",(0,0,0),0)
            for layer in (1,0):
                self.draw_mesh(donor,"sky",layer,(0,0,0),0)
        finally:
            g.Uniform1i(self.shader["background"],0)
            g.Enable(0xb71)
            self.camera_matrix(self.matrix)
    def forward(self):
        c=math.cos(self.pitch)
        return np.array([math.sin(self.yaw)*c,math.sin(self.pitch),math.cos(self.yaw)*c])
    def render(self,w,context):
        if not self.gl or self.failure:return True
        try:self.paint()
        except Exception as exc:
            self.failure=str(exc);self.host.notice(f"Perspective error: {exc}")
            import traceback;traceback.print_exc()
        return True
    def clock_at(self, now):
        elapsed = now - self.started
        return 11100 + int(elapsed * 50) * 1040 // 50 if self.host.k.game == "gp2" else int(elapsed * 1000)

    def paint(self,ids=None):
        h=self.host;g=self.gl;values=h.graphics
        tool=getattr(h,"construction",None)
        if tool and getattr(self,"last_blocks",None)!=tool.ghosts:
            self.last_blocks=tool.ghosts
            if len(self.gpu)>160:self.release_meshes()
        from paint import revision
        signature=revision(h.p)
        if signature != getattr(self,"artwork",None):
            self.artwork=signature
            for key in tuple(self.tex):
                if key[0]=="project":
                    pair=self.tex.pop(key)
                    g.DeleteTextures(2,(C.c_uint*2)(*pair))
            if sum(key[1]=="paint" for key in self.gpu)>32:self.release_meshes()
        combined=h.p["version"]>=2
        if self.preview.options!=(values,combined):
            ids_to_drop=self.texture_names()
            if ids_to_drop:g.DeleteTextures(len(ids_to_drop),(C.c_uint*len(ids_to_drop))(*ids_to_drop))
            self.tex.clear()
            self.preview.configure(values,combined)
        scale=self.get_scale_factor()
        width=max(1,self.get_allocated_width());height=max(1,self.get_allocated_height())
        if self.live.enabled:
            drawn = self.live.paint(ids)
            if ids is None and drawn:
                self.next_material_change = self.clock_at(time.monotonic()) + 20
            if drawn:return
        self.view_bounds=view_rect(values,width,height)
        rect=tuple(round(n*scale) for n in self.view_bounds)
        dest=self.preview.begin(round(width*scale),round(height*scale)) if ids is None else -1
        inspector = getattr(self, "inspection", None)
        if inspector and not inspector.active:
            inspector = getattr(self, "placement", None)
        inspecting = inspector and inspector.active and ids is None
        try:
            if inspecting:
                inspector.begin(dest)
            self.scene_pass(ids,rect)
        finally:
            if inspecting:
                inspector.finish(rect)
            self.preview.finish(dest,rect)
        if self.live.enabled and not self.live.error and self.live.status.startswith(("Editor · preparing","Editor · waiting")):
            self.next_material_change = self.clock_at(time.monotonic()) + 32

    def scene_pass(self,ids,rect):
        h=self.host;g=self.gl;k=h.k;values=h.graphics
        native = self.live.frame
        self.material_clock = 11100+native.tick*1040//50 if native else self.clock_at(time.monotonic())
        self.next_material_change = None
        x0,y0,width,height=self.view_bounds
        g.Viewport(*rect)
        sky=h.p["skies"].get(str(h.region_id),h.region().sky if h.region() else [10,16,25])
        mode=values["Graphics.Haze"]
        haze=[.035+.80*v/255 for v in sky] if h.region() and mode!="off" else [0,0,0]
        flight=h.flight_fog.get_active() and bool(h.region())
        sky_colour=haze if ids is None and not flight else (0,0,0)
        g.Disable(0xc11);g.ClearColor(0,0,0,1);g.Clear(0x4100)
        g.Enable(0xc11);g.Scissor(*rect)
        g.ClearBufferfv(0x1800,0,(C.c_float*4)(*sky_colour,1))
        g.Disable(0xc11);g.Enable(0xb71);g.Disable(0xb44);g.UseProgram(self.program)
        g.Uniform4f(self.shader["selectionColor"],0,0,0,float(ids is not None))
        g.Uniform3f(self.shader["gradientTint"],1,1,1)
        combined=h.p["version"]>=2
        threshold=(0.,.2) if values["Graphics.TextureFilteringMode"]=="nearest" else (.5,0.)
        g.Uniform2f(self.shader["coverage"],*(threshold if combined else (.45,0.)))
        pc=k.game=="gp1"
        fade,black,radial=flight_range(values,pc,h.p["version"]>=2,h.region())
        footprint=furthest_footprint(values,h.region()) if flight else 0
        g.Uniform1f(self.shader["footprint"],footprint/UNIT)
        if footprint:
            r=h.region()
            g.Uniform4f(self.shader["walls"],(r.x+CELL)/UNIT-self.eye[0],(r.x+(r.columns-1)*CELL)/UNIT-self.eye[0],
                        (r.z+CELL)/UNIT-self.eye[2],(r.z+(r.rows-1)*CELL)/UNIT-self.eye[2])
        fog=(fade/UNIT,black/UNIT) if flight else (20,48) if h.region() else (20000000/UNIT,20000001/UNIT)
        ceiling=max(1,h.region().ceiling)*.4/UNIT if h.region() and mode=="atmospheric" else 0
        strength=213 if pc else values["Graphics.HazeStrength"]
        g.Uniform4f(self.shader["atmosphere"],*[min(1,v*strength/25500) for v in sky],ceiling)
        g.Uniform3f(self.shader["eye"],*self.eye)
        g.Uniform1i(self.shader["radial"],int(flight and radial))
        g.Uniform2f(self.shader["fogRange"],*fog)
        g.Uniform3f(self.shader["haze"],*((0,0,0) if flight else haze))
        f=self.forward();right=np.array([math.cos(self.yaw),0,-math.sin(self.yaw)]);up=np.cross(f,right)
        view=np.eye(4);view[:3,:3]=[right,up,-f];view[:3,3]=-view[:3,:3]@self.eye
        cot=projection(values,bool(h.region()),pc)
        near=.025;far=(flight_far_plane(black,footprint,pc)/UNIT if flight else 56) if h.region() else 20000000/UNIT
        proj=np.array([[cot*height/width,0,0,0],[0,cot,0,0],[0,0,-(far+near)/(far-near),-2*near*far/(far-near)],[0,0,-1,0]])
        if combined and (flight or not h.region()):
            proj,factor=preview_scene.frustum(values,bool(h.region()),width,height,black)
        self.matrix=native.matrix if native else proj@view;gpu=np.ascontiguousarray(self.matrix.T,dtype='f4')
        g.UniformMatrix4fv(self.shader["camera"],1,0,gpu.ctypes.data)
        r=h.region()
        if not r and ids is None:
            self.draw_sky(k,proj,view)
        if combined and flight and ids is None and mode=="original" and not native:
            top,bottom,tint=preview_scene.gradient(self.pitch,self.eye[1]*UNIT,sky,factor)
            gradient=np.eye(4)
            gradient[1,1]=(top-bottom)/2
            gradient[1,3]=(top+bottom)/2
            self.camera_matrix(gradient)
            g.Disable(0xb71)
            g.Uniform1i(self.shader["background"],1)
            g.Uniform3f(self.shader["gradientTint"],*tint)
            self.draw_mesh(k,"sky","gradient",(0,0,0),0)
            g.Uniform1i(self.shader["background"],0)
            g.Enable(0xb71)
            self.camera_matrix(self.matrix)
        if r and h.visible["Terrain"]:
            terrain_clip = clip_sides(self.matrix)
            for j in range(r.columns*r.rows):
                cx, cz = block_centre(r, j)
                pos=np.array([cx/UNIT,0,cz/UNIT])
                delta=pos-self.eye
                if np.dot(delta,delta)>max(46,far+6 if flight else 46)**2 or np.dot(delta,f)<-7:continue
                tile,turn,level,detail=view_cell(h,j);pos[1]=level/8
                src,tile,local=display_cell(k,tile,detail)
                tool=getattr(h,"construction",None)
                cell=f"{h.region_id}/{j}"
                if ids is not None and h.p.get("environment")=="City" and not h.locked["Terrain"]:
                    if tool and tool.inside and tool.key==cell:
                        for path,v in tool.records.items():
                            if v["kind"]!="part" or v.get("hidden"):continue
                            from block_library import library
                            name,resource=v["source"].split("/")
                            x,y,z,heading=v["pose"]
                            dx,dz=rotate(x,z,turn*16384)
                            ids.append((cell,path))
                            num=len(ids)
                            g.Uniform4f(self.shader["selectionColor"],(num&255)/255,((num>>8)&255)/255,((num>>16)&255)/255,1)
                            self.draw_mesh(library(name),"shape",int(resource),pos+np.array([dx,y,dz])/UNIT,turn*math.pi/2+heading*math.tau/65536)
                        continue
                    ids.append((cell,None))
                    num=len(ids)
                    g.Uniform4f(self.shader["selectionColor"],(num&255)/255,((num>>8)&255)/255,((num>>16)&255)/255,1)
                ghost=ids is None and tool and h.scope=="Cells" and tool.ghost and cell in tool.ghosts
                if ghost:g.Uniform4f(self.shader["selectionColor"],0,0,0,-1)
                extras=[]
                for lamp in h.p.get("lamps",{}).values():
                    dx,dz=rotate(lamp["x"]-pos[0]*UNIT,lamp["z"]-pos[2]*UNIT,-turn*16384)
                    if max(abs(dx),abs(dz))<=CELL/2+2*lamp["radius"]:
                        extras.append((int(dx+CELL/2),int(lamp["y"]-pos[1]*UNIT),int(dz+CELL/2),lamp["colour"],lamp["radius"]))
                self.draw_mesh(src,"block",(tile,local,turn,tuple(extras)),pos,turn*math.pi/2,
                               clip=terrain_clip,owner=(cell,h.locked["Terrain"]) if self.surface_pass else None)
                if ghost:g.Uniform4f(self.shader["selectionColor"],0,0,0,0)
        self.marker_limit = 48 if r and not flight else far
        self.project_objects(ids)
        if combined and flight and ids is None and not native and h.visible["Gates"]:
            preview_scene.draw_fields(self,black,fade)

    def project_objects(self, ids=None, *, markers_only=False):
        h, g, k = self.host, self.gl, self.host.k
        x0,y0,width,height=self.view_bounds
        self.pick=[]
        for key,o in h.scene.items():
            if not h.shown(o):continue
            pos=np.array([o[a] for a in "xyz"])/UNIT
            distance=np.linalg.norm(pos-self.eye)
            if distance>self.marker_limit or (o.get("kind")=="player" and distance<.025):continue
            if ids is not None:
                ids.append(key)
                number=0 if h.locked[h.layer(o)] else len(ids)
                g.Uniform4f(self.shader["selectionColor"],(number&255)/255,((number>>8)&255)/255,((number>>16)&255)/255,1)
            owner = (key,h.locked[h.layer(o)]) if self.surface_pass else None
            if markers_only:
                lib=None
            elif o.get("kind")=="compound":
                self.draw_compound(k,o,owner);lib=None
            elif "asset" in o:lib,rid=resolve(o["asset"],"SHP")
            elif o.get("kind") in ("actor","player"):
                lib=k;index=o["template"]
                try:
                    if o["kind"]=="player" and h.p["version"]>=2:
                        from custom_maps import VEHICLES
                        from media import kit as vehicle_kit
                        lib=vehicle_kit("gp2", VEHICLES[h.p["vehicle"]])
                        index=lib.player
                    elif "donor_actor" in o:
                        from actors import donor_actor
                        lib,index=donor_actor(o["donor_actor"])
                    rid=u32(lib.script,lib.records[index]+12)
                    if rid not in lib.binding or lib.kind(rid)!="SHP":lib=None
                except (ValueError,KeyError,IndexError,OSError,struct.error):lib=None
            else:lib=None
            if lib:
                typ="shape"
                if o.get("paint") or (lib.game=="gp1" and "asset" in o and h.p["version"]>=2):
                    typ="paint"
                    rid=(o["asset"],tuple((f,tuple(b)) for f,b in o.get("paint",{}).items()),
                         o["yaw"] if lib.game=="gp1" else 0,bool(h.region()))
                self.draw_mesh(lib,typ,rid,pos,o["yaw"]*math.tau/65536,owner=owner)
            cp=self.matrix@[*pos,1.]
            if cp[3]>0:
                screen=((cp[0]/cp[3]+1)*width/2,(1-cp[1]/cp[3])*height/2)
                if 0<=screen[0]<width and 0<=screen[1]<height:
                    sx,sy=x0+screen[0],self.get_allocated_height()-y0-height+screen[1]
                    if self.live.marker(cp,sx,sy):
                        self.pick.append((sx,sy,key,cp[3]))
        if not markers_only:
            g.BindVertexArray(0)
            if hasattr(h,"overlay"):h.overlay.queue_draw()
    def geometry_at(self,x,y):
        if not self.gl or self.failure:return None
        if self.live.frame and not self.live.valid():return None
        self.make_current()
        if self.get_error():return None
        self.attach_buffers()
        g=self.gl;ids=[];pixel=(C.c_ubyte*4)()
        # Read the visible textured surface, including alpha holes and terrain occlusion.
        caps=(0x8db9,0xbd0,0xbe2)  # FRAMEBUFFER_SRGB, DITHER, BLEND
        enabled=[cap for cap in caps if g.IsEnabled(cap)]
        for cap in enabled:g.Disable(cap)
        try:
            self.paint(ids)
            scale=self.get_scale_factor()
            g.ReadPixels(int(x*scale),round(self.get_allocated_height()*scale)-1-int(y*scale),
                         1,1,0x1908,0x1401,C.addressof(pixel))
            if self.live.frame:
                px,py=int(x*scale),round(self.get_allocated_height()*scale)-1-int(y*scale)
                z=C.c_float()
                g.ReadPixels(px,py,1,1,0x1902,0x1406,C.byref(z))
                if not self.live.check_depth(px,py,z.value):return None
        finally:
            for cap in enabled:g.Enable(cap)
            self.queue_render()
        number=pixel[0]+(pixel[1]<<8)+(pixel[2]<<16)
        return ids[number-1] if 0<number<=len(ids) else None
    def unfocus(self,*_):self.keys.clear();self.drag=None;return False
    def ray_plane(self,x,y,altitude):
        if not hasattr(self,"matrix") or (self.live.frame and not self.live.valid()):return None
        inverse=np.linalg.inv(self.matrix)
        x0,y0,width,height=self.view_bounds
        x-=x0;y-=self.get_allocated_height()-y0-height
        if not (0<=x<width and 0<=y<height):return None
        ray=inverse@np.array([2*x/width-1,1-2*y/height,1,1])
        direction=ray[:3]/ray[3]-self.eye
        if abs(direction[1])<1e-7:return None
        t=(altitude/UNIT-self.eye[1])/direction[1]
        if not 0<t<=1:return None
        hit=(self.eye+t*direction)*UNIT
        return round(hit[0]),round(hit[2])
    def press(self,w,e):
        self.grab_focus();self.drag=(e.x,e.y,self.yaw,self.pitch)
        self.movement=None
        h=self.host;o=h.scene.get(h.selected)
        if e.button==1 and h.tool=="Select" and o and not h.locked[h.layer(o)]:
            if e.state&ui.CONTROL:self.movement=("plane",o,self.ray_plane(e.x,e.y,o["y"]))
            elif e.state&ui.ALT:self.movement=("height",o,None)
        return True
    def motion(self,w,e):
        if self.drag and not self.movement:
            x,y,yaw,pitch=self.drag;self.yaw=yaw+(e.x-x)*.006;self.pitch=max(-1.45,min(1.45,pitch-(e.y-y)*.006));self.queue_render()
        return True
    def release(self,w,e):
        if self.drag and self.movement:
            mode,o,origin=self.movement;h=self.host
            if mode=="height":
                alt=o["y"]+round((self.drag[1]-e.y)*max(32,np.linalg.norm(self.eye-np.array([o[a] for a in "xyz"])/UNIT)*48))
                if h.snap:alt=round(alt/h.snap)*h.snap
                h.translate(0,alt-o["y"],0)
            elif origin:
                end=self.ray_plane(e.x,e.y,o["y"])
                if end:h.move_selected(*h.snapped(o["x"]+end[0]-origin[0],o["z"]+end[1]-origin[1]))
            self.drag=None;self.movement=None;return True
        if self.live.frame and not self.live.valid():
            self.drag=None
            return True
        if self.drag and e.button==1 and math.hypot(e.x-self.drag[0],e.y-self.drag[1])<4:
            if self.host.tool!="Select":
                hit=self.ray_plane(e.x,e.y,getattr(self.host,"place_y",0) if self.host.tool!="Paint" else 0)
                if hit:self.host.place(*hit)
                else:self.host.notice("Aim the camera toward the placement altitude.")
                self.drag=None;return True
            hits=[(math.hypot(e.x-x,e.y-y),d,key) for x,y,key,d in getattr(self,"pick",())
                  if key in self.host.scene and not self.host.locked[self.host.layer(self.host.scene[key])]
                  and math.hypot(e.x-x,e.y-y)<ui.size(14)]
            closest=min(hits) if hits else None
            key=closest[2] if closest and closest[0]<=ui.size(6) else self.geometry_at(e.x,e.y)
            if key is None and closest:key=closest[2]
            if isinstance(key,tuple) and hasattr(self.host,"block_hit"):
                self.host.invoke(lambda:self.host.block_hit(*key,extend=bool(e.state&ui.SHIFT)))
            else:self.host.pick_object(key if isinstance(key,str) else None,bool(e.state&ui.SHIFT))
        self.drag=None;return True
    def tick(self):
        now=time.monotonic();dt=min(.08,now-self.last);self.last=now
        if self.get_mapped() and self.next_material_change is not None and self.clock_at(now) >= self.next_material_change:
            self.queue_render()
        if self.get_mapped() and self.keys:
            k=self.keys;speed=dt*(13 if "shift_l" in k or "shift_r" in k else 4)
            self.eye+=self.forward()*(("w" in k or "up" in k)-("s" in k or "down" in k))*speed
            self.eye+=np.array([math.cos(self.yaw),0,-math.sin(self.yaw)])*(("d" in k or "right" in k)-("a" in k or "left" in k))*speed
            self.eye[1]+=(("e" in k)-("q" in k))*speed;self.queue_render()
        return True
    def zoom_by(self,e,delta):
        step=-delta
        if step:self.eye+=self.forward()*step;self.queue_render()
        return True
