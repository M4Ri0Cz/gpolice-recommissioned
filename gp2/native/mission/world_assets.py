"""Import the PAL Back on Patrol sector grid, model polygons and texture resources."""
from array import array
from collections import Counter, defaultdict
from functools import lru_cache
import math
from pathlib import Path
import struct
import sys

from presentation_assets import decode_texture
from collision_assets import authored_substitutions
from urban_regions import read_regions

GROUP = 4864
GRID = 4872
GROUND = 4873
MOB = 4867
COMPACT_GROUND = 0x8581
COMPACT_LOD = 0x8481


def u16(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def polygons(data, relocations):
    """Resolve SHP records against both section bounds and the authored face count."""
    first, end = struct.unpack_from("<2H", data, 18)
    nv, nf = data[8:10]

    @lru_cache(None)
    def visit(p, remaining):
        if not remaining:
            return () if p == end else None
        if p + 12 > end:
            return None
        flags, n = struct.unpack_from("<2H", data, p)
        kind = flags & 7
        textured = kind in (2, 6)
        if kind not in (1, 2, 4, 6) or n not in (3, 4) or textured != (p + 4 in relocations):
            return None
        start = p + (8 if textured else 4)
        indices = data[start:start + n]
        if len(set(indices)) != n or max(indices) >= nv:
            return None
        if kind == 6:
            sizes = (12 + 4 * n,)
        elif textured:
            sizes = (24 if flags & 0x1000 else 20,)
        elif kind == 1:
            sizes = (12,)
        else:
            sizes = (20, 12 + n * 4)
        for size in sizes:
            tail = visit(p + size, remaining - 1)
            if tail is not None:
                return ((p, kind, indices),) + tail
        return None

    result = visit(first, nf)
    if result is None:
        raise ValueError(f"SHP polygon section could not be decoded ({nv} vertices, {nf} faces)")
    return result


def full_vertices(data):
    offset = u16(data, 16)
    scale = u16(data, 2) / 256
    return [tuple(value * scale for value in struct.unpack_from("<3h", data, offset + i * 8))
            for i in range(data[8])]


def pavement_faces(data, relocations, vertex_count, textures):
    first=u16(data,2)
    if first<4 or first>len(data) or (len(data)-first)%16:
        raise ValueError("Invalid compact pavement section")
    for at in range(first,len(data),16):
        material=u32(data,at)
        indices=data[at+4:at+8]
        if at not in relocations or material not in textures or max(indices)>=vertex_count:
            raise ValueError("Invalid compact pavement material or vertex")
        yield material,indices,data[at+8:at+16],(1.,1.,1.),None


def mesh_faces(data, relocations, ground, textures, render_flags=None, project_uv=None):
    """Return material-grouped triangles in model space and native world units."""
    shape_flags = u16(data, 0)
    batches = defaultdict(list)
    surfaces = defaultdict(list)
    if shape_flags == COMPACT_GROUND:
        positions = ground
        records = pavement_faces(data,relocations,len(ground),textures)
    else:
        positions = full_vertices(data)
        records = []
        normal_section = u16(data, 20)
        faces = polygons(data, relocations)
        for i, (p, kind, indices) in enumerate(faces):
            normal = struct.unpack_from("<3h", data, normal_section + 8 * i)
            surface = (*normal, bool(u16(data, p) & 0x80))
            if kind == 6 or (kind == 4 and u16(data,p)&0x80):
                # Textured Gouraud faces append one index per corner after the packed UVs.
                n = len(indices)
                refs = struct.unpack_from(f"<{n}H",data,p+12+2*n)
                if max(refs)>=data[11]:
                    raise ValueError("SHP corner normal exceeds the authored normal array")
                corner_normals = u16(data,22)
                surface = [(*struct.unpack_from("<3h",data,corner_normals+8*k),bool(u16(data,p)&0x80))
                           for k in refs]
            if kind in (2,6):
                records.append((u32(data, p + 4), indices, data[p + 12:p + 20], (1., 1., 1.), surface))
            else:
                base_rgb = data[p + 8:p + 11]
                end = faces[i + 1][0] if i + 1 < len(faces) else normal_section
                if kind == 4:
                    # Both packed orbital and full urban Gouraud records carry
                    # signed corner intensities. Urban preload expands RGB by4;
                    # GP3DGR 800f3fac then multiplies each corner and shifts by4.
                    shades = struct.unpack_from(f"<{len(indices)}h", data, p+12)
                    rgb = [tuple(min(255, (v*shade) >> 2)/255 for v in base_rgb) for shade in shades]
                else:
                    rgb = tuple(min(1., v * 4 / 255) for v in base_rgb)
                records.append((-1, indices, bytes(8), rgb, surface))
            if render_flags is not None:
                material=u32(data,p+4) if kind in (2,6) else -1
                render_flags[material].extend([u16(data,p)&0x100 | (1 if kind in (1,4) else 0)]*(len(indices)-2))
    for ordinal,(material, indices, uv, rgb, surface) in enumerate(records):
        w, h = textures[material][:2] if material != -1 else (1, 1)
        face = [(*positions[index], (uv[i * 2] + .5) / w, (uv[i * 2 + 1] + .5) / h,
                 *(rgb[i] if isinstance(rgb,list) else rgb))
                for i, index in enumerate(indices)]
        if project_uv and ordinal in project_uv:
            mapped = project_uv[ordinal]
            if len(mapped)!=2*len(face):
                raise ValueError("Project face and texture corners disagree")
            face = [(*v[:3], *mapped[i*2:i*2+2], *v[5:]) for i,v in enumerate(face)]
        batch = batches[material]
        batch.extend((face[0], face[1], face[2]))
        surfaces[material].append(surface[:3] if isinstance(surface,list) else surface)
        if len(face) == 4:
            batch.extend((face[0], face[2], face[3]))
            surfaces[material].append([surface[k] for k in (0,2,3)] if isinstance(surface,list) else surface)
    return batches, surfaces


def rotate(x, z, yaw):
    yaw %= 65536
    if yaw % 16384 == 0:
        return ((x, z), (z, -x), (-x, -z), (-z, x))[yaw // 16384]
    a = math.tau * yaw / 65536
    c, s = math.cos(a), math.sin(a)
    return c * x + s * z, -s * x + c * z


def placements(grid, ground_cells=None, perimeter=False, region=None, road_cells=None, lamps=None, placement_levels=None):
    """Expand the authored coarse, 4 by 4 and 2 by 2 cell transforms of one dome."""
    ptr = {p: u32(grid, p) for p in range(4, 140, 4)}
    if region is None:
        region = read_regions(grid)[0]
    ox, oz = region.x, region.z
    w, d = region.columns, region.rows
    rows = region.cells

    def cells(data, nx, nz, side, parent):
        px, py, pz, yaw = parent
        for i, (tile, packed) in enumerate(struct.iter_unpack("<Bb", data)):
            lx = ((i % nx) + .5 - nx / 2) * side
            lz = (nz / 2 - i // nx - .5) * side
            dx, dz = rotate(lx, lz, yaw)
            yield tile, (px + dx, py + (packed >> 2) * 2048, pz + dz,
                         (yaw + (packed & 3) * 16384) & 65535)

    def instances(tile, parent, count_table, start_table, stride):
        px, py, pz, yaw = parent
        count = grid[ptr[count_table] + tile]
        start = u16(grid, ptr[start_table] + stride * tile)
        for index in range(start, start + count):
            x, y, z, angle, slot = struct.unpack_from("<3i2H", grid, ptr[0x68] + index * 20)
            if slot >= ptr[0x0c]:
                raise ValueError(f"GRD model slot {slot} exceeds table bounds")
            dx, dz = rotate(x, z, yaw)
            model = u32(grid,ptr[0x88]+slot*12)
            pose = (px+dx,py+y,pz+dz,(yaw+angle)&65535)
            if placement_levels is not None:
                placement_levels[model,pose] = (count_table,coarse_key)
            yield model,pose

    def collect_lamps(tile, pose, count_table, start_table):
        if lamps is None:
            return
        x,y,z,heading = pose
        start = u16(grid,ptr[start_table]+2*tile)
        for i in range(start,start+grid[ptr[count_table]+tile]):
            packed,colour,radius = struct.unpack_from("<IHH",grid,ptr[0x84]+8*i)
            # GRD uses signed 10/12/10 coordinates in units of 128.
            lx = ((packed>>22)^512)-512
            ly = (((packed>>10)&4095)^2048)-2048
            lz = ((packed&1023)^512)-512
            dx,dz = rotate(128*lx,128*lz,heading)
            if radius:
                lamps.append((coarse_key,count_table,(int(x+dx),int(y+128*ly),int(z+dz),colour,radius)))


    middle = (ox + w * 65536, 0, oz + d * 65536, 0)
    if perimeter:
        # The retail region loader adds one coarse cell to each side and
        # duplicates the nearest authored row/column into it (including corners).
        west, east = int(ox>0), int(ox+w*131072<8192000)
        south, north = int(oz>0), int(oz+d*131072<8192000)
        padded = bytearray()
        for rz in range(-north, d + south):
            for rx in range(-west, w + east):
                index = min(d - 1, max(0, rz)) * w + min(w - 1, max(0, rx))
                padded.extend(rows[2 * index:2 * index + 2])
        rows = padded
        w += west+east
        d += north+south
        middle = (middle[0]+(east-west)*65536,0,middle[2]+(north-south)*65536,0)
    ext=getattr(grid,"ext",None)
    for index,(coarse, pose) in enumerate(cells(rows, w, d, 131072, middle)):
        if ext:
            row,col=divmod(index,w)
            if perimeter:row-=north;col-=west
            j=max(0,min(region.rows-1,row))*region.columns+max(0,min(region.columns-1,col))
            coarse=ext[0].get((ox,oz,j),coarse)
        coarse_key = (int(pose[0])>>17,int(pose[2])>>17)
        collect_lamps(coarse,pose,0x6c,0x78)
        yield from instances(coarse, pose, 0x30, 0x40, 4)
        start = ptr[0x18] + coarse * 32
        for mi,(medium, mpose) in enumerate(cells(grid[start:start + 32], 4, 4, 32768, pose)):
            if ext:medium=ext[1].get((coarse,mi),medium)
            collect_lamps(medium,mpose,0x70,0x7c)
            yield from instances(medium, mpose, 0x34, 0x44, 4)
            start = ptr[0x20] + medium * 8
            for index, (fine, fpose) in enumerate(cells(grid[start:start + 8], 2, 2, 16384, mpose)):
                # At the fine level the high six bits supply the upper overlay's
                # height. The floor, including its mesh, uses the subblock Y.
                fx, _, fz, heading = fpose
                dy=0
                if ext:
                    fine=ext[2].get((medium,index),fine)
                    dy=ext[3].get((medium,index),0)
                fpose = (fx, mpose[1]+dy, fz, heading)
                if ground_cells is not None:
                    ground_cells[int(fx), int(fz)] = (fine, int(mpose[1])+dy, heading // 16384)
                if road_cells is not None:
                    overlay = grid[ptr[0x2c] + medium * 4 + index]
                    lower = (fine-1) % 50 + 1 if fine else 0
                    if ext:lower=ext[4][fine]
                    upper = 50 + (overlay >> 2) if overlay else 0
                    rise = (grid[start + index * 2 + 1] >> 2) * 2048
                    road_cells[int(fx) // 16384, int(fz) // 16384] = (
                        lower, heading // 16384, int(mpose[1])+dy, upper,
                        ((mpose[3] // 16384) + (overlay & 3)) & 3, int(mpose[1]) + rise)
                yield from instances(fine, fpose, 0x3c, 0x4c, 2)


def spawn_pose(data):
    # The first event's Appear operand is the placement, even in Testing Ground
    # where the player is entity 76 and entity 4 belongs to a different craft.
    event = u32(data, u32(data, 16))
    action = u32(data, u32(data, event+8))
    if data[event+2:event+4] != b"\x00\x01" or u32(data, action) != 5:
        raise ValueError("Unsupported initial deployment event")
    return struct.unpack_from("<3iH", data, u32(data, action+4)+28)


def outdoor_light(surface, heading):
    if surface is None:  # tiled pavement takes a separate original rendering path
        return 112 / 128
    nx, ny, nz, lit = surface
    if not lit:
        return 127 / 128
    wx, wz = rotate(nx, nz, heading)
    return (54 + max(0., 47 * (ny - wx - wz) / 16384)) / 128


def vertex_normals(surfaces, heading=0):
    result = {}
    for material, triangles in surfaces.items():
        values = array("h")
        for surface in triangles:
            for n in surface if isinstance(surface,list) else [surface]*3:
                if n is None:
                    values.extend((0,16384,0,2))
                else:
                    x,z=rotate(n[0],n[2],heading)
                    values.extend((round(x),n[1],round(z),int(n[3])))
        result[material]=values
    return result


def put_normals(out, batches):
    out.write(struct.pack("<I",sum(len(v)//4 for v in batches.values())))
    for _, values in sorted(batches.items()):
        values=array("h",values)
        if sys.byteorder=="big":values.byteswap()
        values.tofile(out)


def instance_lamps(sources,x,y,z,pavement,flat):
    """GP3DGR 800efd24 selects the two strongest sources for an instance."""
    slots = [(0,0,0,0,0,0)]*2
    for px,py,pz,colour,radius in sources:
        dx,dy,dz = px-x,py-y,pz-z
        if flat:
            distance = max(abs(dx),abs(dz))+(min(abs(dx),abs(dz))>>1)
        else:
            xy = max(abs(dx),abs(dy))+(min(abs(dx),abs(dy))>>1)
            distance = max(xy,abs(dz))+(min(xy,abs(dz))>>1)
        limit = radius if pavement else 2*radius
        if distance>=limit:
            continue
        strength = min(255,(limit-distance)*256//limit)
        slot = int(slots[1][0]<slots[0][0])
        if strength<=slots[slot][0]:
            continue
        if pavement:
            normal = (0,-16384,0)
        else:
            if flat:
                horizontal = min(abs(dx),abs(dz))
                dy = (horizontal>>2)+(horizontal>>3)
                distance += dy>>1
            normal = tuple(int(-v*16384/distance) for v in (dx,dy,dz)) if distance else (0,-11585,-11585)
        slots[slot] = (strength,radius&255,colour,*normal)
    return tuple(slots)


def city_light_selector(lamps):
    buckets = defaultdict(list)
    for owner,level,source in lamps:
        buckets[owner,level].append(source)

    @lru_cache(None)
    def candidates(owner):
        cx,cz = owner
        sources = list(buckets[owner,0x6c])
        # 800eee3c: own coarse lamps, the eight neighbours, then own subcells.
        for dx,dz in ((-1,0),(1,0),(0,1),(0,-1),(-1,1),(1,1),(1,-1),(-1,-1)):
            neighbour = cx+dx,cz+dz
            sources.extend(buckets[neighbour,0x6c])
            sources.extend(buckets[neighbour,0x70])
        sources.extend(buckets[owner,0x70])
        return sources

    @lru_cache(None)
    def select(owner,x,y,z,pavement,flat):
        return instance_lamps(candidates(owner),x,y,z,pavement,flat)
    return select


def flatten_world(instances, models, surfaces, compact, mutable_keys, normal_batches=None, light_groups=None, light_setup=None, model_flags=None, flag_batches=None):
    geometry = defaultdict(lambda: array("f"))
    solids = []
    spans = defaultdict(list)
    lights = defaultdict(list)

    @lru_cache(None)
    def oriented_normals(rid,heading):
        return vertex_normals(surfaces[rid],heading)

    @lru_cache(None)
    def oriented(rid, heading):
        groups = {}
        points = []
        for material, vertices in models[rid].items():
            transformed = []
            factors = [(tuple(outdoor_light(n,heading) for n in s) if isinstance(s,list)
                        else (outdoor_light(s,heading),)*3) for s in surfaces[rid][material]]
            for i, (x, y, z, u, v, r, g, b) in enumerate(vertices):
                rx, rz = rotate(x, z, heading)
                points.append((rx, y, rz))
                light = factors[i // 3][i % 3]
                transformed.append((rx, y, rz, u, v, r * light, g * light, b * light))
            groups[material] = transformed
        if not points:
            return groups, None
        axes = list(zip(*points))
        return groups, tuple(min(a) for a in axes) + tuple(max(a) for a in axes)

    for rid, (x, y, z, heading) in instances:
        if light_setup:
            select,levels,scales = light_setup
            level,owner = levels.get((rid,(x,y,z,heading)),(0x34,(int(x)>>17,int(z)>>17)))
            pavement = rid in compact
            flat = not pavement and level==0x30 and scales[rid]>=2000
            lighting = (int(flat),*select(owner,int(x),int(y),int(z),pavement,flat))
        else:
            lighting = (0,(0,)*6,(0,)*6)
        groups, box = oriented(rid, heading)
        key=(int(x)>>7,int(z)>>7)
        removable=rid not in compact and (key in mutable_keys or 1670<=rid<=1672)
        for material, vertices in groups.items():
            if flag_batches is not None:
                flag_batches[material].extend(model_flags[rid][material])
            if normal_batches is not None:
                normal_batches[material].extend(oriented_normals(rid,heading)[material])
            batch = geometry[material]
            if light_groups is not None and vertices:
                lights[material].append((round(x),round(y),round(z),len(batch)//8,len(vertices),lighting))
            if removable and vertices:
                spans[material].append((*key,len(batch)//8,len(vertices)))
            for vx, vy, vz, tu, tv, r, g, b in vertices:
                batch.extend((vx + x, vy + y, vz + z, tu, tv, r, g, b))
        if rid not in compact and box and box[4] - box[1] >= 2048:
            solids.append((box[0] + x, box[1] + y, box[2] + z, box[3] + x, box[4] + y, box[5] + z))
    ranges=[]
    first=0
    for material,vertices in sorted(geometry.items()):
        ranges.extend((x,z,first+offset,n) for x,z,offset,n in spans[material])
        if light_groups is not None:
            light_groups.extend((x,y,z,first+offset,n,spec) for x,y,z,offset,n,spec in lights[material])
        first+=len(vertices)//8
    return geometry, solids, ranges


def put_mesh(out, batches):
    out.write(struct.pack("<I", len(batches)))
    for material, vertices in sorted(batches.items()):
        if isinstance(vertices, array):
            packed = vertices
        else:
            packed = array("f", (v for vertex in vertices for v in vertex))
        out.write(struct.pack("<iI", material, len(packed) // 8))
        if sys.byteorder == "big":
            packed = array("f", packed)
            packed.byteswap()
        packed.tofile(out)


def force_field_mesh(model, bounds):
    """Expand the region's 65536-square field SHP on its four sides and ceiling."""
    x0, y0, z0, x1, y1, z1 = bounds
    pitch = 65536
    ys = range((y0 // pitch) * pitch + pitch // 2, y1, pitch)
    xs = range(x0 + pitch // 2, x1, pitch)
    zs = range(z0 + pitch // 2, z1, pitch)
    panels = defaultdict(lambda: array("f"))
    for material, vertices in model.items():
        target = panels[material]
        for height in ys:
            for center in xs:
                for z, sign in ((z0, 1), (z1, -1)):
                    for vx, vy, _, u, v, r, g, b in vertices:
                        target.extend((center + sign * vx, height + vy, z, u, v, r, g, b))
            for center in zs:
                for x, sign in ((x0, -1), (x1, 1)):
                    for vx, vy, _, u, v, r, g, b in vertices:
                        target.extend((x, height + vy, center + sign * vx, u, v, r, g, b))
        for x in xs:
            for z in zs:
                for vx, vy, _, u, v, r, g, b in vertices:
                    target.extend((x + vx, y1, z + vy, u, v, r, g, b))
    return panels


def export_world(disc, output_path, mission=None, *, sector_skies=None):
    group = mission.group if mission else GROUP
    resources = disc.group(group)
    types = {rid: u32(disc.archive, header + 12) >> 16 for rid, (header, size) in resources.items()}
    get = lambda rid: disc.resource(group, rid)
    mutable_keys=set()
    substitutes=defaultdict(set)
    def bottom(model):
        data=get(model)
        return abs(u16(data,2)*struct.unpack_from("<h",data,0x1e)[0]>>8)
    for old,new,x,_,z in authored_substitutions(disc,group):
        key=x>>7,z>>7
        mutable_keys.add(key)
        if new: substitutes[key].add((new,bottom(new)-bottom(old)))
    scene_ranges=[]
    replacements=[]
    region_normals=[]
    replacement_normals=[]
    region_light_groups=[]
    replacement_light_groups=[]
    region_flags=[]
    replacement_flags=[]
    textures = {rid: decode_texture(disc, rid, group) for rid in resources if types[rid] == 118}
    # GP3DGR 800eaa90..800eaba0 selects ABR from the IMG palette-count flags.
    # These bits belong to the image, not TEX's packing/transparency flags.
    texture_blends = {}
    for rid in textures:
        image = get(u32(get(rid),20))
        # RGBA v1 stores height here. It has no PAL blend flags.
        flags = 0 if image[:4]==b"RGBA" and getattr(disc,"project_stills",False) else u16(image,6)
        texture_blends[rid] = 0 if flags&0x200 else 3 if flags&0x400 else 2 if flags&0x800 else 1
    animations = {}
    for rid in resources:
        if types[rid] == 2273:
            sequence = get(rid)
            offset, count, duration = struct.unpack_from("<IHH", sequence)
            frames = [u32(sequence, offset + i * 8) for i in range(count)]
            if not duration or not frames or any(f not in textures for f in frames):
                raise ValueError(f"Invalid material animation {rid}")
            animations[rid] = duration, frames
            textures[rid] = textures[frames[0]]
            texture_blends[rid] = texture_blends[frames[0]]

    with Path(output_path).with_name("texture-blend.bin").open("wb") as out:
        out.write(b"WOJABR1\0"+struct.pack("<I",len(texture_blends)))
        for rid,mode in sorted(texture_blends.items()):out.write(struct.pack("<II",rid,mode))

    reference = get(GROUND)
    ground = [tuple(round(c / 4096) * 4096 for c in vertex) for vertex in full_vertices(reference)]
    models = {}
    surfaces = {}
    model_flags = {}
    compact = set()
    for rid in resources:
        if types[rid] != 282:
            continue
        data = get(rid)
        kind = u16(data, 0)
        if kind == COMPACT_LOD:
            # Far pavement references the shared nine-vertex lattice. The
            # current urban renderer draws the fine lattice at every distance.
            list(pavement_faces(data,set(disc.relocations(group,rid)),9,textures))
            continue
        if kind == COMPACT_GROUND:
            compact.add(rid)
        model_flags[rid]=defaultdict(list)
        models[rid], surfaces[rid] = mesh_faces(data, set(disc.relocations(group, rid)), ground, textures, model_flags[rid], getattr(disc,"face_uv",{}).get(rid))
        if kind==COMPACT_GROUND:
            model_flags[rid]={material:[0]*(len(vertices)//3) for material,vertices in models[rid].items()}
    with Path(output_path).with_name("model-scales.bin").open("wb") as sizes:
        for rid in sorted(models):
            if rid not in compact:
                sizes.write(struct.pack("<HH",rid,u16(get(rid),2)))
    from fragment_assets import export_fragment_parts
    export_fragment_parts(Path(output_path).with_name("destruction-parts.bin"),disc,group,models,compact)
    mission_script = get(mission.script_id if mission else MOB)
    spawn = spawn_pose(mission_script)
    grid_id = mission.grid_id if mission else GRID
    report = {"instances": 0, "models": len(models), "materials": len(textures), "triangles": 0,
              "field_triangles": 0, "solids": 0, "spawn": spawn}
    grid = get(grid_id) if grid_id is not None else None
    if grid is None:
        from space_assets import read_space_scene, export_space_sky
        scene = read_space_scene(disc,group)
        regions = scene.regions
        if sector_skies is not None:
            from space_assets import bake_space_mesh
            variants = list(dict.fromkeys(sector_skies))
            with Path(output_path).with_name("sector-skies.bin").open("wb") as skies:
                skies.write(struct.pack("<8sII", b"GPEDSKY1", len(regions), len(variants)))
                for layers in sector_skies:
                    skies.write(struct.pack("<I", variants.index(layers)))
                for layers in variants:
                    for mode in (1, 0):
                        put_mesh(skies, bake_space_mesh((o for o in layers if o.mode == mode), models))
        export_space_sky(scene,models,Path(output_path).with_name("sky.bin"),surfaces)
    else:
        regions = read_regions(grid)
    with Path(output_path).open("wb") as out:
        out.write(b"WOJWLD5\0")
        out.write(struct.pack("<3dII", *spawn, len(textures)))
        for rid, (w,h,rgba) in sorted(textures.items()):
            out.write(struct.pack("<III", rid,w,h))
            out.write(rgba)
        out.write(struct.pack("<I",len(models)))
        for rid,model in sorted(models.items()):
            out.write(struct.pack("<I",rid))
            put_mesh(out,model)
        out.write(struct.pack("<I",len(animations)))
        for rid,(duration,frames) in sorted(animations.items()):
            out.write(struct.pack("<III",rid,duration,len(frames)))
            out.write(struct.pack(f"<{len(frames)}I",*frames))
        out.write(struct.pack("<I",len(regions)))
        spawn_regions = []
        placed = Counter()
        for index,region in enumerate(regions):
            if grid is None:
                scene_ranges.append([])
                replacements.append([])
                region_normals.append({})
                replacement_normals.append([])
                region_light_groups.append([]);replacement_light_groups.append([])
                region_flags.append({});replacement_flags.append([])
                objects = [obj for obj in scene.objects if obj.region == index]
                # The orbital render path selects each compound LOD from the live view.
                geometry = {}
                fields,solids = {}, []
                ox,oz,nx,nz = 0,0,0,0
                c,e = region.center,region.half_extent
                bounds = tuple(v-e for v in c)+tuple(v+e for v in c)
                domain = bounds
                gates = b""
                heights = []
                placed.update(obj.model for obj in objects)
            else:
                cells = {}
                lamps,levels = [],{}
                instances = list(placements(grid,cells,perimeter=True,region=region,lamps=lamps,placement_levels=levels))
                scales = {rid:u16(get(rid),2) for rid in models}
                light_setup = city_light_selector(lamps),levels,scales
                normals=defaultdict(lambda:array("h"))
                light_groups=[]
                flags=defaultdict(list)
                geometry,solids,ranges = flatten_world(instances,models,surfaces,compact,mutable_keys,normals,light_groups,light_setup,model_flags,flags)
                region_flags.append(flags)
                variant_flags=[]
                region_light_groups.append(light_groups)
                variant_light_groups=[]
                region_normals.append(normals)
                variant_normals=[]
                scene_ranges.append(ranges)
                variants=[]
                for rid,(x,y,z,heading) in instances:
                    key=int(x)>>7,int(z)>>7
                    if rid in compact or key not in substitutes: continue
                    for new,dy in sorted(substitutes[key]):
                        normals=defaultdict(lambda:array("h"))
                        light_groups=[]
                        flags=defaultdict(list)
                        replacement,_,_=flatten_world([(new,(x,y+dy,z,heading))],models,surfaces,compact,set(),normals,light_groups,light_setup,model_flags,flags)
                        variant_flags.append(flags)
                        variant_light_groups.append(light_groups)
                        variant_normals.append(normals)
                        variants.append((*key,new,replacement))
                replacements.append(variants)
                replacement_normals.append(variant_normals)
                replacement_light_groups.append(variant_light_groups)
                replacement_flags.append(variant_flags)
                ox,oz = region.x,region.z
                nx,nz = region.columns*8,region.rows*8
                heights = [cells[ox+x*16384+8192,oz+z*16384+8192][1]
                           for z in range(nz) for x in range(nx)]
                bottom = min(cell[1] for cell in cells.values())
                domain = (ox,bottom,oz,ox+nx*16384,region.ceiling,oz+nz*16384)
                bounds = (ox+131072,bottom,oz+131072,domain[3]-131072,region.ceiling,domain[5]-131072)
                fields = force_field_mesh(models[region.force_field],bounds)
                gates = region.gate_records + region.link_records
                placed.update(rid for rid,pose in instances)
            if sector_skies is not None:
                if region.contains(spawn):
                    spawn_regions.append(index)
            elif (grid is None and len(regions)==1) or (domain[0]<=spawn[0]<domain[3] and domain[2]<=spawn[2]<domain[5]):
                spawn_regions.append(index)
            put_mesh(out,geometry)
            put_mesh(out,fields)
            out.write(struct.pack("<6i6i2i2I",*bounds,*domain,ox,oz,nx,nz))
            if heights:
                out.write(struct.pack(f"<{len(heights)}i",*heights))
            out.write(struct.pack("<I",len(solids)))
            for box in solids:
                out.write(struct.pack("<6f",*box))
            out.write(struct.pack("<II",len(region.gate_records)//16 if grid else 0,
                                  len(region.link_records)//16 if grid else 0))
            out.write(gates)
            report["triangles"]+=sum(len(v)//24 for v in geometry.values())
            report["field_triangles"]+=sum(len(v)//24 for v in fields.values())
            report["solids"]+=len(solids)
            if index in spawn_regions:
                report["play_bounds"]=bounds
        if sector_skies is not None and spawn_regions:
            spawn_regions = [spawn_regions[-1]]
        if len(spawn_regions)!=1:
            raise ValueError(f"Player placement has ambiguous region membership {spawn_regions}")
        out.write(struct.pack("<I",spawn_regions[0]))
    with Path(output_path).with_name("placed-ranges.bin").open("wb") as out:
        for ranges in scene_ranges:
            out.write(struct.pack("<I",len(ranges)))
            for row in ranges:
                out.write(struct.pack("<iiII",*row))
    with Path(output_path).with_name("placed-replacements.bin").open("wb") as out:
        for variants in replacements:
            out.write(struct.pack("<I",len(variants)))
            for x,z,model,batches in variants:
                out.write(struct.pack("<iii",x,z,model))
                put_mesh(out,batches)
    if grid is not None:
        Path(output_path).with_name("urban-sky.bin").write_bytes(bytes(c for region in regions for c in region.sky))
    with Path(output_path).with_name("mesh-flags.bin").open("wb") as out:
        out.write(b"WOJFLG2\0")
        out.write(struct.pack("<I",len(models)))
        for rid in sorted(models):
            flags=[flag for material in sorted(model_flags[rid]) for flag in model_flags[rid][material]]
            out.write(struct.pack("<II",rid,len(flags)))
            out.write(struct.pack(f"<{len(flags)}H",*flags))
        def put_flags(batches):
            flags=[flag for material in sorted(batches) for flag in batches[material]]
            out.write(struct.pack("<I",len(flags)))
            out.write(struct.pack(f"<{len(flags)}H",*flags))
        out.write(struct.pack("<I",len(regions)))
        for flags,variants in zip(region_flags,replacement_flags):
            put_flags(flags)
            out.write(struct.pack("<I",len(variants)))
            for variant in variants:put_flags(variant)
    # These unlit Gouraud laser meshes replace their base RGB with the
    # drawable's packed orbital override. Preserve authored corner weights.
    laser_shades = {}
    for rid in (5075,5077,5078):
        if rid not in models:
            continue
        data=get(rid);weights=[]
        for p,kind,indices in polygons(data,set(disc.relocations(group,rid))):
            if kind!=4 or u16(data,p)&0x80:
                raise ValueError("Unexpected original laser shade layout")
            corners=struct.unpack_from(f"<{len(indices)}h",data,p+12)
            weights.extend(corners[k] for k in (0,1,2))
            if len(indices)==4:weights.extend(corners[k] for k in (0,2,3))
        if len(weights)!=sum(map(len,models[rid].values())):
            raise ValueError("Laser shade count mismatch")
        laser_shades[rid]=weights
    with Path(output_path).with_name("laser-shades.bin").open("wb") as out:
        out.write(b"WOJLSH1\0")
        out.write(struct.pack("<I",len(laser_shades)))
        for rid,weights in sorted(laser_shades.items()):
            out.write(struct.pack("<II",rid,len(weights)))
            out.write(struct.pack(f"<{len(weights)}h",*weights))
    with Path(output_path).with_name("model-shapes.bin").open("wb") as out:
        out.write(b"WOJSHP1\0")
        out.write(struct.pack("<I",len(models)))
        for rid in sorted(models):
            out.write(struct.pack("<HH",rid,u16(get(rid),0)))
    with Path(output_path).with_name("model-radii.bin").open("wb") as out:
        out.write(b"WOJRAD1\0")
        out.write(struct.pack("<I",len(models)))
        for rid in sorted(models):
            data=get(rid)
            # GP3DGR800cf080 uses this scale sphere for ordinary drawables.
            # This differs from the bound-derived collision-debris sphere.
            radius=(4700*u16(data,2))>>8
            out.write(struct.pack("<Ii",rid,radius))
    with Path(output_path).with_name("city-lights.bin").open("wb") as out:
        out.write(b"WOJCLT2\0");out.write(struct.pack("<I",len(region_light_groups)))
        for groups,variants in zip(region_light_groups,replacement_light_groups):
            for spans in [groups,*variants]:
                out.write(struct.pack("<I",len(spans)))
                for x,y,z,first,count,(flat,a,b) in spans:
                    out.write(struct.pack("<3i2IB",x,y,z,first,count,flat))
                    for light in (a,b):
                        out.write(struct.pack("<BBH3h",*light))
                if spans is groups:out.write(struct.pack("<I",len(variants)))

    with Path(output_path).with_name("lighting.bin").open("wb") as out:
        out.write(b"WOJLIT1\0")
        out.write(struct.pack("<I",len(models)))
        for rid in sorted(models):
            out.write(struct.pack("<I",rid))
            put_normals(out,vertex_normals(surfaces[rid]))
        out.write(struct.pack("<I",len(regions)))
        for normals,variants in zip(region_normals,replacement_normals):
            put_normals(out,normals)
            out.write(struct.pack("<I",len(variants)))
            for variant in variants:put_normals(out,variant)
    report.update(instances=sum(placed.values()),placed_models=dict(sorted(placed.items())),
                  regions=len(regions),spawn_region=spawn_regions[0])
    return report
