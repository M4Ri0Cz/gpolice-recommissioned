"""Expand PAL GP3DGR sector collider records and SHP planes for the native host."""
from functools import lru_cache, reduce
import operator
from pathlib import Path
import struct

from pal_disc import BOOT_HASH, BOOT_NAME, BOOT_SIZE, checked_member, form1_data


def u16(data, p):
    return struct.unpack_from("<H", data, p)[0]


def u32(data, p):
    return struct.unpack_from("<I", data, p)[0]


def quarter(x, z, yaw):
    return ((x, z), (z, -x), (-x, -z), (-z, x))[(yaw >> 14) & 3]


def boot_sine(disc):
    with disc.track.open("rb") as stream:
        code = checked_member(stream, disc.files, BOOT_NAME, BOOT_SIZE, BOOT_HASH)
    start = 2048 + 0x8004c744 - u32(code, 24)
    table = struct.unpack_from("<1025h", code, start)
    def sine(yaw):
        angle = (yaw & 0xffff) >> 4
        i = angle & 1023
        return table[1024-i if angle & 1024 else i] * (-4 if angle & 2048 else 4)
    return sine


def boundaries(bounds, ceiling, gates, wall_indices):
    """GP3DGR 800e1888. Gate pieces are emitted in original broad-phase order."""
    x0, z0, x1, z1 = bounds
    def box(center, half):
        return (0, *center, *half, 0, 0, 0, 0, 0, 0, 0)
    records = []
    for normal, fixed, begin, end, heading in [
            (2, z1-98304, x0+65536, x1-65536, 0),
            (2, z0+98304, x0+65536, x1-65536, 32768),
            (0, x0+98304, z0+131072, z1-131072, 49152),
            (0, x1-98304, z0+131072, z1-131072, 16384)]:
        def piece(a, b, bottom, top):
            c = [0, (bottom+top)//2, 0]
            h = [0, (top-bottom)//2, 0]
            c[normal], h[normal] = fixed, 32768
            c[2-normal], h[2-normal] = (a+b)//2, (b-a)//2
            records.append(box(c, h))
        for gate in sorted((g for g in gates if g[3] == heading), key=lambda g: g[2-normal]):
            tangent = gate[2-normal]
            piece(begin, tangent-32768, -129024, ceiling)
            wall_indices[gate[4]]=len(records)
            piece(tangent-32768, tangent+32768, (gate[1]|1)+30720, ceiling)
            piece(tangent-32768, tangent+32768, -129024, (gate[1]|1)-10240)
            begin = tangent+32768
        piece(begin, end, -129024, ceiling)
    lid = box(((x0+x1)//2, ceiling+16384, (z0+z1)//2),
              ((x1-x0)//2-65536, 16384, (z1-z0)//2-65536))
    return records, lid


def authored_substitutions(disc,group,*,include_partition=False):
    """Read each class-6 MOB replacement and the position passed to its constructor."""
    script_id,=(rid for rid in disc.group(group) if disc.resource_type(group,rid)==5500)
    script=disc.resource(group,script_id)
    record=u32(script,8)
    for _ in range(u16(script,0)):
        if record<20 or record+12>len(script):raise ValueError("Invalid PAL MOB placement offset")
        if struct.unpack_from("<i",script,record+4)[0]>=0 and script[record+9]==6:
            old,new=struct.unpack_from("<2I",script,record+12)
            row=(old,new,*struct.unpack_from("<3i",script,record+28))
            yield (*row,u16(script,record+66)) if include_partition else row
        record=u32(script,record)
    if record:raise ValueError("Unterminated PAL MOB placement chain")


def sector_data(disc, group_id, grid_id, gate_records=None, replacement_records=None):
    grid = disc.resource(group_id, grid_id)
    ptr = {p: u32(grid, p) for p in range(4, 140, 4)}
    sine = boot_sine(disc)
    ext=getattr(grid,"ext",None)
    planes = []
    substitutes={}
    @lru_cache(None)
    def bottom(shape_id):
        data=disc.resource(group_id,shape_id)
        return abs(u16(data,2)*struct.unpack_from("<h",data,30)[0]>>8)
    if replacement_records is not None:
        for old,new,x,_,z in authored_substitutions(disc,group_id):
            if new:
                substitutes.setdefault((x>>7,z>>7),set()).add((old,new,bottom(new)-bottom(old)))
    @lru_cache(None)
    def shape(rid, yaw):
        data = disc.resource(group_id, rid)
        if not u16(data, 0) & 0x40:
            return len(planes), 0
        start = 48 if u16(data, 0) & 0x100 else 40
        count = u16(data, start+6)
        if count > 256 or start+12*count > len(data):
            raise ValueError(f"Invalid plane table on SHP {rid}")
        index = len(planes)
        s, c = sine(yaw), sine(yaw+16384)
        for j in range(count):
            x,y,z,_,d = struct.unpack_from("<4hi", data, start+12*j)
            planes.append(((x*c+z*s)>>14, y, (z*c-x*s)>>14, d))
        return index, count

    @lru_cache(None)
    def extent(rid, yaw):
        data = disc.resource(group_id, rid)
        scale = u16(data, 2)
        min_z,x,y,z = struct.unpack_from("<4h",data,32)
        if yaw & 16383:
            s,c = sine(yaw), sine(yaw+16384)
            ex = max(abs((((x*c>>14)+(v*s>>14))*scale)>>8) for v in (z,min_z))
            ez = max(abs((((v*c>>14)+(-x*s>>14))*scale)>>8) for v in (z,min_z))
        else:
            ex, ez = ((z,x) if yaw & 16384 else (x,z))
            ex, ez = ex*scale>>8, ez*scale>>8
        return ex,y*scale>>8,ez

    def instances(tile, center, heading, side, count_tab, offsets, partition):
        px,py,pz = center
        start = u16(grid,ptr[offsets]+4*tile)
        for j in range(grid[ptr[count_tab]+tile]):
            x,y,z,angle,slot,flags = struct.unpack_from("<3iHHI",grid,ptr[0x68]+20*(start+j))
            if flags & 0xff0:
                continue
            rid = u32(grid,ptr[0x88]+12*slot)
            ex,ey,ez = extent(rid,angle)
            # Sector-loader preprocessing at 800da5e4, before 800e1f2c.
            y &= ~1
            if abs(x)+ex>side or abs(z)+ez>side:
                y |= 1
                if x+ex>side and x-ex < -side:
                    x=0
                if z+ez>side and z-ez < -side:
                    z=0
            dx,dz = quarter(x,z,heading)
            def bounds(shape_id):
                ex,ey,ez=extent(shape_id,angle)
                if heading & 16384:ex,ez=ez,ex
                if y&1:ex,ez=min(ex,side-abs(dx)),min(ez,side-abs(dz))
                return ex,ey,ez
            combined=(heading+angle)&65535
            key=(px+dx)>>7,(pz+dz)>>7
            for old,new,dy in sorted(substitutes.get(key,())):
                first,n=shape(new,combined)
                replacement_records.append((region_i,len(records),old,new,dy,*bounds(new),first,n))
            offset,count=shape(rid,combined)
            yield (rid,px+dx,py+y,pz+dz,*bounds(rid),offset,count,*partition)

    regions = []
    for region_i in range(u16(grid,2)):
        reg = u32(grid,ptr[4]+4*region_i)
        ox,oz,ceiling,w,h,from_gates,to_gates = struct.unpack_from("<3i4B",grid,reg)
        rows = reg+28+16*(from_gates+to_gates)
        gates = []
        for i in range(to_gates):
            p = reg+28+16*i
            gx,gy,gz,_,yaw = struct.unpack_from("<3iHH",grid,p)
            dest = grid[p+16*to_gates+13]
            gates.append((gx,gy,gz,yaw,i,dest))
        x1,z1 = ox+w*131072, oz+h*131072
        indices={}
        edges,lid = boundaries((ox,oz,x1,z1),ceiling,[g for g in gates if g[5]!=region_i],indices)
        if gate_records is not None:
            for gx,gy,gz,yaw,i,dest in gates:
                gate_records.append((region_i,dest,i,gx,gy,gz,yaw,ceiling,indices.get(i,-1),
                                     u16(grid,reg+28+16*(to_gates+i)+14),
                                     struct.unpack_from("<b",grid,reg+28+16*i+12)[0]))
        records = list(edges)
        for row in range(-int(z1 < 8192000), h+int(oz>0)):
            cz = z1-row*131072-65536
            for col in range(-int(ox>0),w+int(x1<8192000)):
                cx = ox+col*131072+65536
                cell = min(max(row,0),h-1)*w+min(max(col,0),w-1)
                coarse, packed = struct.unpack_from("<Bb", grid, rows+2*cell)
                if ext:coarse=ext[0].get((ox,oz,cell),coarse)
                cy,heading = (packed>>2)*2048,(packed&3)*16384
                partition = (cx,cy,cz,65536,0)
                records.extend(instances(coarse,(cx,cy,cz),heading,65536,0x30,0x40,partition))
                uniform = u16(grid,ptr[0x40]+4*coarse+2)&0x20
                medtab = ptr[0x18]+32*coarse
                for dz in (49152,16384,-16384,-49152):
                    for dx in (-49152,-16384,16384,49152):
                        lx,lz = quarter(dx,dz,-heading)
                        mi = ((65536-lz)>>15)*4+((lx+65536)>>15)
                        medium, mp = struct.unpack_from("<Bb",grid,medtab+2*mi)
                        if ext:medium=ext[1].get((coarse,mi),medium)
                        mx,my,mz = cx+dx,cy+(mp>>2)*2048,cz+dz
                        part = (mx,my,mz,16384,1)
                        if not u16(grid,ptr[0x44]+4*medium+2)&2:
                            records.extend(instances(medium,(mx,my,mz),heading+(mp&3)*16384,16384,
                                                     0x34,0x44,part))
                        if ext and any((medium,j) in ext[3] for j in range(4)):
                            for j in range(4):
                                a,b=quarter((j%2)*16384-8192,8192-(j//2)*16384,heading+(mp&3)*16384)
                                height=my+ext[3].get((medium,j),0)
                                records.append((0,mx+a,height-65536,mz+b,8192,65536,8192,0,0,mx+a,height,mz+b,8192,2))
                        elif not uniform:
                            bottom = (my-129024)>>1
                            records.append((0,mx,bottom,mz,16384,bottom+129024,16384,0,0,mx,my,mz,16384,2))
                if uniform:
                    height = cy+(struct.unpack_from("<b",grid,medtab+1)[0]>>2)*2048
                    records.append((0,cx,height-65536,cz,65536,65536,65536,0,0,*partition))
        records.append(lid)
        regions.append(records)
    return regions, planes


def orbital_data(disc, group):
    # GP3DSP 800d3b50. The collision query always reads the compound's first
    # SHP handle in each 24-byte record, independent of visible LOD/alternate.
    from space_assets import rotation, relative_position
    data=disc.resource(group,8727)
    regions,planes=[],[]
    for i in range(u32(data,4)):
        header=u32(data,8+4*i)
        records=[]
        for j in range(u32(data,header+24)):
            instance=header+52+236*j
            model,*origin=struct.unpack_from("<I3i",data,instance+4)
            basis=rotation(*struct.unpack_from("<3h",data,instance+38))
            compound=disc.resource(group,model)
            for k in range(u32(compound,4)):
                shape,_,dx,dy,dz,_=struct.unpack_from("<II3iI",compound,8+24*k)
                raw=disc.resource(group,shape)
                mins=struct.unpack_from("<3h",raw,28)
                maxs=struct.unpack_from("<3h",raw,34)
                radius=max(0,*maxs,*(-v for v in mins))
                radius=((((radius>>1)*0x376d & 0x7fffffff)>>12)*u16(raw,2))>>8
                center=relative_position((dx,dy,dz),basis,origin)
                first=len(planes)
                plane_start=48 if u16(raw,0)&0x100 else 40
                count=u16(raw,plane_start+6)
                for n in range(count):
                    nx,ny,nz,_,d=struct.unpack_from("<4hi",raw,plane_start+12*n)
                    normal=tuple((nx*basis[m]+ny*basis[m+3]+nz*basis[m+6])>>14 for m in range(3))
                    planes.append((*normal,d))
                records.append((shape,*center,radius,radius,radius,first,count,0,0,0,0,3))
        regions.append(records)
    return regions,planes


def export_collision(disc, group_id, grid_id, path):
    gate_records=[];replacements=[]
    if grid_id is None:
        regions,planes=orbital_data(disc,group_id)
    else:
        regions,planes=sector_data(disc,group_id,grid_id,gate_records,replacements)
    with Path(path).open("wb") as out:
        out.write(struct.pack("<8sII",b"WOJCOL5",len(regions),len(planes)))
        for plane in planes:
            out.write(struct.pack("<4i",*plane))
        for records in regions:
            out.write(struct.pack("<I", len(records)))
            for record in records:
                out.write(struct.pack("<14i",*record))
        # MAING 800b3f20: 40-byte actor contact profiles. The constructor
        # 80026908 sets +36 to the union of six event subscriptions.
        with disc.track.open("rb") as stream:
            main=form1_data(stream,*disc.files["MAING.BIN"])
        profiles={}
        for j in range(41):
            row=struct.unpack_from("<10I",main,0x57d14+j*40)
            profiles[row[0]]=row[1],reduce(operator.or_,row[3:9])
        out.write(struct.pack("<I",len(profiles)))
        for tag,(touch,events) in sorted(profiles.items()):
            out.write(struct.pack("<III",tag,touch,events))
        out.write(struct.pack("<I",len(gate_records)))
        for gate in gate_records:out.write(struct.pack("<11i",*gate))
        if grid_id is not None:
            out.write(struct.pack("<II",0,len(replacements)))
            for change in replacements:out.write(struct.pack("<10i",*change))
            return
        orbital=disc.resource(group_id,8727)
        sectors=u32(orbital,4)
        out.write(struct.pack("<I",sectors))
        for i in range(sectors):
            h=u32(orbital,8+4*i)
            x,y,z,extent=struct.unpack_from("<4i",orbital,h+4)
            # GP3DSP 800d00a0 computes this separate sphere for 80098a68.
            radius=((extent>>8)*0x6eda)>>6
            out.write(struct.pack("<4i",x,y,z,radius))
        for cid in (4304,4351,4358):
            compound=disc.resource(group_id,cid)
            if u32(compound,4)!=1:
                raise ValueError(f"Unexpected GP3DSP debris compound {cid}")
            rid=u32(compound,8)
            model=disc.resource(group_id,rid)
            bounds=struct.unpack_from("<6h",model,28)
            radius=max(*bounds[3:],*(-n for n in bounds[:3]))
            radius=((((radius>>1)*0x376d & 0x7fffffff)>>12)*u16(model,2))>>8
            start=48 if u16(model,0)&0x100 else 40
            count=u16(model,start+6)
            out.write(struct.pack("<3i",rid,radius,count))
            for j in range(count):
                x,y,z,_,d=struct.unpack_from("<4hi",model,start+j*12)
                out.write(struct.pack("<4i",x,y,z,d))
