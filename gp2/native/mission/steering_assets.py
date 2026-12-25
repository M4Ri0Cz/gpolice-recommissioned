"""Extract the retail integer direction and unit-vector lookup tables."""
import struct

from pal_disc import BOOT_NAME, BOOT_HASH, BOOT_SIZE, checked_member


def export_steering(disc, stage, mission=None):
    with disc.track.open("rb") as image:
        boot = checked_member(image, disc.files, BOOT_NAME, BOOT_SIZE, BOOT_HASH)
    base = int.from_bytes(boot[24:28], "little")
    def table(address, entries, width=2):
        offset = 2048 + address - base
        data = boot[offset:offset + entries * width]
        if offset < 2048 or len(data) != entries * width:
            raise ValueError("Steering table outside retail boot program")
        return data
    (stage / "steering.bin").write_bytes(
        b"WOJSTR1\0" + table(0x8004c744, 1025) + table(0x8004a594, 1025)
        + table(0x8004c2f0, 257, 4))
    if mission is not None:
        export_mounts(disc, stage, mission.group)
        if mission.grid_id is not None:
            export_roads(disc, stage, mission)
        script = disc.resource(mission.group, mission.script_id)
        from vehicle_assets import PLAYER_MOUNTS, deployment, export_raptor_gait, export_weapons
        model=player_model=deployment(script)[1]
        export_weapons(disc,mission.group,model,stage / "player-weapons.bin")
        if model==3483:
            export_raptor_gait(disc,stage / "raptor-gait.bin")
        count, = struct.unpack_from("<H",script)
        entity, = struct.unpack_from("<I",script,8)
        roads = {}
        for _ in range(count):
            nxt, kind = struct.unpack_from("<Ii",script,entity)
            if kind >= 0 and script[entity+9] in (0, 14):
                # Story 7 hands the player over to a second class-0 record (the
                # Rhino); export its own mounts as player-weapons-MODEL.bin.
                other, = struct.unpack_from("<I",script,entity+12)
                if other != player_model and other in PLAYER_MOUNTS:
                    if other==3483:
                        export_raptor_gait(disc,stage / "raptor-gait.bin")
                    export_weapons(disc,mission.group,other,stage / f"player-weapons-{other}.bin")
            if kind >= 0 and script[entity+9] in (4, 5):
                model, = struct.unpack_from("<I",script,entity+12)
                shape = disc.resource(mission.group, model)
                if len(shape) >= 32:
                    scale, = struct.unpack_from("<H",shape,2)
                    lower_y, = struct.unpack_from("<h",shape,30)
                    clearance = int((-lower_y*scale) / 256)
                    roads[model] = 100 if script[entity+9] == 4 and clearance < 10 else clearance
            entity = nxt
        with (stage / "road-models.bin").open("wb") as out:
            out.write(b"WOJROD1\0")
            for model,clearance in sorted(roads.items()):
                out.write(struct.pack("<Ii",model,clearance))


def export_roads(disc, stage, mission):
    from urban_regions import read_regions
    from world_assets import placements

    grid = disc.resource(mission.group, mission.grid_id)
    regions = []
    template_ids = {0}
    for region in read_regions(grid):
        cells = {}
        for _ in placements(grid, perimeter=True, region=region, road_cells=cells):
            pass
        x0 = min(x for x, z in cells)
        z0 = min(z for x, z in cells)
        width = max(x for x, z in cells) - x0 + 1
        height = max(z for x, z in cells) - z0 + 1
        packed = bytearray(struct.pack("<iiII", x0, z0, width, height))
        for z in range(z0, z0 + height):
            for x in range(x0, x0 + width):
                tile = cells[x, z]
                template_ids.update((tile[0], tile[3]))
                packed.extend(struct.pack("<BBiBBi", *tile))
        regions.append(packed)
    with disc.track.open("rb") as image:
        overlay = checked_member(image, disc.files, "GP3DGR.BIN", 340240,
                                 "d5e6880c4e152b67cc5db4f6be32eaf2cb06217f6e6a7c2867c68643c58932ec")
    with (stage / "road-map.bin").open("wb") as out:
        out.write(b"WOJLAN2\0" + struct.pack("<II", len(template_ids), len(regions)))
        for index in sorted(template_ids):
            # GP3DGR's 800c09f0 uses 52 bytes per template. The director reads
            # three candidate manoeuvres for each of its 4 by 4 lane cells.
            start = 0x488a8 + index * 52
            out.write(bytes((index,)) + overlay[start:start + 52])
        for region in regions:
            out.write(region)


MUZZLE_NODES = (0x10027, 0x10025, 0x1005e, 0x1005d, 0x1005c, 0x1005b, 0x1005a,
                0x10059, 0x10058, 0x10057, 0x10046, 0x10146, 0x10023, 0x10026, 0x10024)


def export_mounts(disc, stage, group):
    import struct

    output = bytearray(b"WOJMNT3\0")
    identity = (16384, 0, 0, 0, 16384, 0, 0, 0, 16384)
    for rid in disc.group(group):
        if disc.resource_type(group, rid) != 2263:
            continue
        data = disc.resource(group, rid)
        if not any(struct.unpack_from("<I", data, off)[0] in MUZZLE_NODES
                   for off in range(0, len(data)-3, 40)):
            continue
        parents = []
        for offset in range(0, len(data), 40):
            name, children, _, *transform = struct.unpack_from("<IIH9h3i", data, offset)
            while parents and parents[-1][0] == 0:
                parents.pop()
            if parents:
                parents[-1][0] -= 1
                _, rotation, origin, ancestor = parents[-1]
            else:
                rotation, origin, ancestor = identity, (0, 0, 0), 0
            local, translation = transform[:9], transform[9:]
            absolute = tuple(sum(local[row*3+k] * rotation[k*3+col] for k in range(3)) >> 14
                             for row in range(3) for col in range(3))
            center = tuple(origin[col] + (sum(translation[k] * rotation[k*3+col]
                           for k in range(3)) >> 14) for col in range(3))
            if name in MUZZLE_NODES:
                output.extend(struct.pack("<IIi3i9hI", rid, MUZZLE_NODES.index(name), translation[0], *center, *absolute, ancestor))
            parents.append([children, absolute, center, name if name in (0x10023, 0x10026, 0x10024) else ancestor])
        if any(parent[0] for parent in parents):
            raise ValueError(f"Incomplete gun mount hierarchy {rid}")
    (stage / "gun-mounts.bin").write_bytes(output)
