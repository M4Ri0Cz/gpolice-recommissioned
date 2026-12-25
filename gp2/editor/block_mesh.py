"""Non-destructive mesh operations. Stock vertices stay on the local disc."""
import math

from assets import model
from media import u16
from world_assets import COMPACT_GROUND, full_vertices, pavement_faces


def original(k,rid):
    raw=k.get(rid)
    if k.game=="gp2" and u16(raw,0)==COMPACT_GROUND:
        vs=[[round(x/4096)*4096 for x in v] for v in full_vertices(k.get(4873))]
        faces=[]
        for mat,ids,uv,*_ in pavement_faces(raw,set(k.reloc(rid)),len(vs),k.binding):
            w,h,_=k.texture(mat)
            faces.append((list(ids),mat,[v/(h if i%2 else w) for i,v in enumerate(uv)],[63]*3))
        return vs,256,faces
    vs,s,faces=model(k,rid)
    return list(map(list,vs)),s,[(list(ids),m,list(uv),c) for ids,m,uv,c in faces]


def bake(k,rid,recipe):
    v,scale,faces=original(k,rid)
    if set(recipe)-{"ops","solid"}:raise ValueError("Unknown mesh options")
    for op in recipe.get("ops",[]):
        tag,*args=op
        if tag=="move":
            i,x,y,z=args
            v[i]=[x,y,z]
            continue
        if tag=="vertex":
            v.append(args)
            continue
        if tag=="face":
            ids,m=args
            faces.append((ids,m,[0.,0.,1.,0.,1.,1.,0.,1.][:2*len(ids)],[63]*3))
            continue
        if tag=="weld":
            src,dst=args
            for ids,*_ in faces:
                ids[:]=[dst if j==src else j for j in ids]
            continue
        i=args[0]
        ids,m,uv,c=faces[i]
        if tag=="delete":faces.pop(i)
        elif tag=="flip":
            faces[i]=(ids[::-1],m,[a for j in reversed(range(len(ids))) for a in uv[j*2:j*2+2]],c)
        elif tag=="split":
            start=len(v)
            v.extend(v[j][:] for j in ids)
            faces[i]=(list(range(start,len(v))),m,uv,c)
        elif tag=="triangulate":
            faces[i:i+1]=[([ids[0],ids[j],ids[j+1]],m,uv[:2]+uv[j*2:j*2+4],c)
                          for j in range(1,len(ids)-1)]
        elif tag=="surface":
            _,material,du,dv,sx,sy,degrees,fit=args
            angle=math.radians(degrees)
            cs,sn=math.cos(angle),math.sin(angle)
            if fit:uv=[0.,0.,.99,0.,.99,.99,0.,.99][:len(ids)*2]
            data=[]
            for x,y in zip(uv[::2],uv[1::2]):
                x,y=(x-.5)*sx,(y-.5)*sy
                data.extend((x*cs-y*sn+.5+du,x*sn+y*cs+.5+dv))
            faces[i]=(ids,m if material==-1 else material,data,c)
        elif tag in ("extrude","inset"):
            centre=[sum(v[j][a] for j in ids)/len(ids) for a in range(3)]
            new=[]
            for j in ids:
                new.append(len(v))
                v.append([round(centre[a]+(v[j][a]-centre[a])*args[1]) if tag=="inset"
                          else v[j][a]+args[1+a] for a in range(3)])
            faces[i]=(new,m,uv,c)
            for a,b in enumerate(ids):
                t=(a+1)%len(ids)
                faces.append(([b,ids[t],new[t],new[a]],m,[0.,0.,.99,0.,.99,.99,0.,.99],c))
        else:raise ValueError(f"Unknown mesh action {tag}")
    if not faces or any(len(x)!=3 or any(type(a)!=int or not -32768<=a<=32767 for a in x) for x in v):
        raise ValueError("Mesh needs faces and signed 16-bit vertex coordinates")
    for i,(ids,m,uv,c) in enumerate(faces):
        if len(ids) not in (3,4) or len(set(ids))!=len(ids) or min(ids)<0 or max(ids)>=len(v):
            raise ValueError(f"Invalid polygon {i}")
        a,b,d=[v[j] for j in ids[:3]]
        u=[x-y for x,y in zip(b,a)]
        w=[x-y for x,y in zip(d,a)]
        if not any(u[j]*w[j-1]!=w[j]*u[j-1] for j in range(3)):
            raise ValueError(f"Zero area at face {i}")
        if m is not None:
            if m not in k.binding or k.kind(m) not in ("TEX","ATX"):raise ValueError(f"Unavailable material {m}")
            from assets import first_frame
            size=k.texture(first_frame(k,m))[:2]
            if any(not 0<=round(x*size[j%2])<=255 for j,x in enumerate(uv)):
                raise ValueError(f"Face {i} UV outside byte range. Reduce scale or pan.")
    return v,scale,faces
