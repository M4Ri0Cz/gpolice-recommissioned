"""Compile a project into a fresh, disposable native playtest directory."""
from copy import copy
import graphics
import json
import os
from pathlib import Path
import shutil
import struct
from desktop_io import clone_file
from players import select
import tempfile
import textwrap
from media import pc_snapshot, ROOT, PC_ROOT, PC_DATA, CUE, pc, pal, resolve
from assets import AssetBank
from mission import script_bytes
from project import entities,source,validate
from terrain import rebuild

from disc_assets import MissionDisc

class OverlayDisc(MissionDisc):
    """Original reader API over a private copy of one group's changed records."""
    def __init__(self,k,changes):
        src=pal()
        self.track=src.track;self.files=src.files
        self.archive=bytearray(src.archive)
        self.entries=dict(k.binding);self.target=k.group
        self.face_uv = getattr(changes,"face_uv",{})
        self.project_stills = bool(self.face_uv)
        self.wide={rid:v[0] for rid,v in changes.items() if hasattr(v[0],"ext")}
        for rid,(data,refs,flags) in changes.items():
            pos=len(self.archive)
            self.archive.extend(struct.pack("<5I",0,len(data),0,flags,len(refs))+data)
            self.archive.extend(struct.pack(f"<{len(refs)}I",*refs))
            self.entries[rid]=(pos,len(data))
    def resource(self,group,rid):
        if group==self.target and rid in self.wide:return self.wide[rid]
        return super().resource(group,rid)

    def group(self,g):return self.entries if g==self.target else pal().group(g)


def copy_file(src,dst):
    clone_file(src,dst)


def compile_gp2(k,p,changes,stage,sector_skies=None):
    from import_mission import prepare
    from map_light_assets import export_world
    from collision_assets import export_collision
    from steering_assets import export_roads
    from ambient_traffic_assets import export_ambient
    cache = Path(os.environ.get("WOJ_MISSION_CACHE", ROOT / ".local/native-mission"))
    if not cache.is_absolute():
        raise ValueError("WOJ_MISSION_CACHE must be absolute")
    base=prepare(CUE,cache,k.category,k.number)
    out=stage/"mission"
    # Reflink when available. The native exporters may replace several sidecars.
    shutil.copytree(base,out,copy_function=clone_file)
    for rid in (k.script_id,k.objective_id):
        if rid in changes:(out/f"{rid}.bin").write_bytes(changes[rid][0])
    (out/"mission.txt").write_text(f'{p["title"]}\n{k.script_id} {k.objective_id}\n',encoding="utf-8")
    if p["logic"]=="custom":
        (out/"briefing.txt").write_text(p["briefing"],encoding="utf-8")
        (out/"debrief.txt").write_text(p["title"]+"\n",encoding="utf-8")
    # Geometry also depends on class-6 MOB replacements. Any edited placement
    # keeps the full export path. A pure event/text edit can use the kit sidecars.
    if not p["objects"] and changes.keys()<={k.script_id,k.objective_id}:
        return out
    disc=OverlayDisc(k,changes)
    unified = p["version"] >= 2
    if unified:
        from custom_maps import prepare_custom
        prepare_custom(p, k, disc, out)
    export_world(disc,out/"world.bin",k.route,sector_skies=sector_skies)
    # Preserve palette index zero for the actual imported textures, including
    # the PC shield atlas. The original kit masks cannot cover donor IDs.
    if unified or p["textures"] or any(info[2]>>16 in (118,2273) for info in changes.values()):
        from gamma_assets import export_gamma
        extra = {}
        if unified and k.grid:
            from media import kit, decode_texture
            pc_kit = kit("gp1", 1)
            extra = {100000+i: decode_texture(pc_kit, i, pc_kit.group, with_indices=True)
                     for i in range(7112, 7123)}
        export_gamma(disc, k.group, out/"gamma.bin", extra)
    if unified or any("donor_actor" in o for o in p["objects"].values()):
        from hierarchy_assets import export_hierarchies
        from steering_assets import export_mounts
        export_hierarchies(disc,k.group,out/"hierarchy.bin")
        export_mounts(disc,out,k.group)
    export_collision(disc,k.group,k.grid_id,out/"collision.bin")
    if unified:
        from steering_assets import export_steering
        from cockpit_assets import export_cockpit_completion
        export_steering(disc, out, k.route)
        export_cockpit_completion(out / "cockpit-completion.bin", disc=disc, group=k.group)
    elif k.grid:
        export_roads(disc,out,k.route)
    if k.grid:
        export_ambient(disc,out,k.route)
    return out


def prepare_gp1_data(stage):
    out=stage/"data";out.mkdir()
    # Only installed game media enter this view, never player settings or saves.
    media={".MPG",".RDT",".RDA",".RDI",".RDR",".RDX",".DA",".BMP",".HLP",".TAG",".CFG"}
    for f in PC_DATA.iterdir():
        if f.is_file() and f.suffix.upper() in media:
            if f.name.upper() in ("RES.RDA","RES.RDT","GPOLICE.CFG"):
                copy_file(f,out/f.name.upper())
            else:
                try:(out/f.name.upper()).symlink_to(f.resolve())
                except OSError:copy_file(f,out/f.name.upper())
    return out


def compile_gp1(k,p,changes,stage):
    out = prepare_gp1_data(stage)
    patch_gp1_mission(k,p,changes,out)
    return out


def patch_gp1_mission(k,p,changes,out,campaign=False):
    archive = pc()
    root=bytearray((out/"RES.RDA").read_bytes())
    edits={k.group:changes}
    override_brief = campaign and (p["briefing"] or p["title"] != f"Mission {k.number}")
    if p["logic"]=="custom" or override_brief:
        brief_group=archive.ids[f"RDA Brief{k.number}"]
        brief_id=archive.ids[f"FEB Brief{k.number}"]
        original,refs,meta=archive.record(archive.group(brief_group)[brief_id])
        from mission import Buffer
        brief=Buffer(original)
        # FEB section 1 points at a counted array of wrapped briefing lines.
        count,_,table=struct.unpack_from("<HHI",original)
        sections=struct.unpack_from(f"<{count}I",original,table)
        entry=next((entry for entry in sections if struct.unpack_from("<I",original,entry+4)[0]==1),None)
        if entry is None:raise ValueError("This PC kit has no text briefing section")
        lines=[p["title"],""]+[line for paragraph in p["briefing"].splitlines()
                              for line in (textwrap.wrap(paragraph,44) or [""])]
        if campaign and p["logic"]=="original" and not p["briefing"]:
            line_table = struct.unpack_from("<I", original, entry)[0]
            count = struct.unpack_from("<I", original, line_table)[0]
            for offset in struct.unpack_from(f"<{count}I", original, line_table + 4):
                lines.append(original[offset:original.index(b"\0", offset)].decode("latin1"))
        strings=[brief.append_record(line.encode("latin1")+b"\0") for line in lines]
        brief.put("I",entry,brief.words([len(strings),*strings]))
        edits[brief_group]={brief_id:(brief,refs,meta[1])}
        if k.objective_id in changes:
            edits[brief_group][k.objective_id]=changes[k.objective_id]
    elif k.objective_id in changes:
        edits[archive.ids[f"RDA Brief{k.number}"]]={k.objective_id:changes[k.objective_id]}
    with (out/"RES.RDT").open("ab") as target:
        def append(data,refs,flags,reserved=0):
            target.write(bytes((-target.tell())%4))
            loc=target.tell()*16+5
            target.write(struct.pack("<5I",loc,len(data),reserved,flags,len(refs)))
            target.write(data);target.write(struct.pack(f"<{len(refs)}I",*refs))
            return loc
        for group_id,replacements in edits.items():
            group_data,group_refs,group_meta=archive.record(archive.root[group_id])
            group=bytearray(group_data);max_id=max(replacements)
            if len(group)<20+max_id*4:
                # OEM RDA slots use tagged value 1 for unbound resources.
                # Group unload treats an untagged entry as a loaded pointer.
                missing=max_id+1-(len(group)-16)//4
                group.extend(struct.pack("<I",1)*missing)
                struct.pack_into("<I",group,8,(len(group)-16)//4)
            for rid,(data,refs,flags) in replacements.items():
                struct.pack_into("<I",group,16+4*rid,append(data,refs,flags))
            total=sum(len(replacements[i][0]) if i in replacements else len(archive.record(v)[0])
                      for i,v in enumerate(archive.table(group)) if v>257 and v&3==1)
            struct.pack_into("<I",group,12,total)
            struct.pack_into("<I",root,16+4*group_id,append(group,group_refs,group_meta[1],group_meta[0]))
    (out/"RES.RDA").write_bytes(root)
    return out


def compile_project(p,stage,*,progress=None):
    from custom_maps import require_games
    validate(p)
    route=require_games(project=p)
    stage=Path(stage).resolve()
    if progress:
        progress("preflight")
    if stage.exists() and any(stage.iterdir()):raise ValueError("Build destination must be empty")
    stage.parent.mkdir(parents=True,exist_ok=True)
    if progress:
        progress("linking")
    k=source(p);bank=linked_assets(p)
    if progress:
        progress("linked")
    with tempfile.TemporaryDirectory(dir=stage.parent,prefix=".gped-build-") as temp:
        work=Path(temp)/"package";work.mkdir()
        if k.game == "gp2":
            out = compile_gp2(k,p,bank.changed,work, getattr(bank,"sector_skies",None))
        else:
            out = compile_gp1(k,p,bank.changed,work)
        if route.role == "custom":
            (out/"gped-session.txt").write_text(f'1 {p["version"]} {p["environment"]} primary\n')
        if getattr(bank,"stills",None):
            (out/"stills.json").write_text(json.dumps(bank.stills,sort_keys=True))
        work.rename(stage)
        return stage/out.name


class PlacementTerrain:
    """One completed modular terrain link for an editor's placement checks only."""

    def __init__(self):
        self.key = self.bank = None

    def fork(self):
        # The remaining linker appends resources, including during the
        # second preflight after modal review. Keep every allocation private.
        result = copy(self.bank)
        result.changed = self.bank.changed.copy()
        result.claimed = self.bank.claimed.copy()
        result.serial = self.bank.serial.copy()
        return result

    def link(self, k, p, bank, builder):
        from block_link import PlacementLayout
        if p["textures"] or any(b["link"] for b in p["blocks"].values()):
            return bank, builder(k, p, bank)

        def ordered(value):
            return json.dumps(value, ensure_ascii=False, allow_nan=False, separators=(",", ":"))

        # Props claim resources and slots before the first cell. Repeated
        # references reuse both. Any change to first-use order or the terrain
        # must start with a fresh bank. Script and entities link afterwards.
        props, lamps = p["props"], p.get("lamps", {})
        sources = tuple(dict.fromkeys(o["asset"] for o in props.values()))
        terrain = {n:v for n,v in p.items() if n not in ("script", "objects", "props", "lamps")}
        layout_key = ordered(terrain), sources
        key = layout_key, ordered((props, lamps))
        if self.bank is None or self.bank.target is not k or self.key != key:
            if self.bank is not None and self.bank.target is k and self.key[0] == layout_key:
                layout, bank = self.layout, self.fork()
            else:
                layout = PlacementLayout()
            grid = builder(k, p, bank, layout=layout)
            self.bank, self.grid, self.key, self.layout = bank, grid, key, layout
        return self.fork(), self.grid


def linked_assets(p, *, terrain_cache=None):
    k=source(p);bank=AssetBank(k)
    if p["version"]>=2:
        from custom_maps import check_objectives
        check_objectives(p,k)
    painted=any(o.get("paint") for o in p["props"].values())
    if painted:
        import paint
        paint.install(bank,p)
    def replace(rid,pair):
        flags=(pal().resource_type(k.group,rid)<<16 if k.game=="gp2" else pc().record(k.binding[rid])[2][1])
        bank.changed[rid]=(*pair,flags)
    for key,ref in p["textures"].items():bank.texture(*resolve(ref,"TEX"),replace=int(key))
    terrain_edits=("districts","cells","gates","skies","props","details","lamps")
    if k.grid and (p["fill"] is not None or any(p.get(key) for key in terrain_edits)):
        builder=rebuild
        if p["version"]==3:
            from block_link import rebuild as builder
        if terrain_cache is not None and not painted and p["version"] == 3:
            bank, grid = terrain_cache.link(k, p, bank, builder)
        else:
            grid = builder(k, p, bank)
        replace(k.grid_id, grid)
    elif not k.grid and k.game=="gp2" and (p["props"] or p.get("orbitals") or "sectors" in p):
        from orbital import rebuild_space, link_backgrounds
        if "sectors" in p:
            bank.sector_skies = link_backgrounds(k,p,bank)
        replace(8727,rebuild_space(k,p,bank))
    from actors import link_actor
    models = {key:link_actor(bank,o["donor_actor"],o["template"])
              for key,o in p["objects"].items() if "donor_actor" in o}
    script,refs,mot=script_bytes(k,p,entities(p),models)
    replace(k.script_id,(script,refs))
    if mot is not None:replace(k.objective_id,(mot,[]))
    if painted:paint.check_counts(bank)
    return bank


def launch_spec(p,stage,replay=None,captures=None,*,profile=None):
    stage=Path(stage).resolve();home=stage/"home";cfgdir=home/"config"
    cfgdir.mkdir(parents=True,exist_ok=True);(stage/"saves").mkdir(exist_ok=True)
    env=dict(os.environ,HOME=str(home),XDG_CONFIG_HOME=str(cfgdir),XDG_DATA_HOME=str(home/"data"),
             XDG_STATE_HOME=str(home/"state"),XDG_CACHE_HOME=str(home/"cache"))
    if os.name == "nt":
        env.update(USERPROFILE=str(home), LOCALAPPDATA=str(home/"local"),
                   APPDATA=str(home/"roaming"), TEMP=str(home), TMP=str(home))
    values = graphics.read() if profile is None else graphics.validate(profile)
    if os.name == "nt":
        values = {**values, "Editor.Window": "windowed"}
    route=select(p)
    exe=route.build.path
    for key in ("GP1_CAMPAIGN_MAPS","GP2_CAMPAIGN_MAPS","GPED_MAP_LIBRARY","WOJ_LAUNCHER",
                "WOJ_NATIVE_BINARY","WOJ_CAMPAIGN_REVISION","GP_NATIVE_CONFIG","WOJ_CONFIG","GPED_PLAYER"):
        env.pop(key,None)
    if env.get("GPED_PLAYTEST_STATE") != str(stage.parent/"mission-state.json") or stage.name != "run":
        env.pop("GPED_PLAYTEST_STATE",None)
    if route.role != "gp1":
        ini=cfgdir/"GPoliceWOJ.ini"
        graphics.write_ini(ini, values, custom=route.role == 'custom')
        if route.role == "custom":
            mission = stage / "mission"
            (mission / "custom-hud.txt").write_text(values["Editor.Layout"])
            effects = graphics.combined_effects(values)
            (mission / "custom-graphics.txt").write_text("%d %d %d\n" % effects)
        env["WOJ_CONFIG"]=str(ini)
        cmd=[exe,"--config",ini,stage/"mission","flight",replay or "",captures or ""]
        if os.name == "nt":
            cmd.insert(1,"--windowed")
    else:
        ini=cfgdir/"GPoliceNative.ini"
        graphics.write_ini(ini, values, PC_ROOT)
        env.update(GP_AUTOPLAY="1",GP_NATIVE_CONFIG=str(ini))
        cmd=[exe,pc_snapshot(),stage/"data",stage/"saves",ini]
    if not exe.is_file():raise ValueError(f"Missing native game executable {exe}")
    return list(map(str,cmd)),env
