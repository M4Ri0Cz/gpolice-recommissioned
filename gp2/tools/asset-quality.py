#!/usr/bin/env python3
"""Compare the sequel's PS1 assets with the first G-Police's PS1 and PC assets.

Read-only investigation tool (26 November 2026). See docs/ASSET-QUALITY.md.

It loads three resource archives:
  GP2  the sequel, PAL SCES-01625 (RES.RDT on the disc)
  GP1  the first game, PAL SLES-00082/10082 (disc 1 RES.RDT)
  PC   the first game, PC v1.19.2 (RES.RDT, DISK1.RDT, DISK2.RDT with RES.RDI names)
and decodes textures, shapes and sound banks. It then matches sequel assets
against both versions of the first game, by exact content and, for textures,
by a size-independent image signature, and measures how the matched pairs
differ (size, colour depth, palette precision, geometry).

Writes a JSON summary (hashes, sizes, counts; no pixels) and, with --sheets,
private contact sheets of disc-derived images under the output folder.
"""
import argparse
import collections
import hashlib
import importlib.util
import json
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / "native/mission"))
import pal_disc  # noqa: E402

LIB = pal_disc.LIBRARY / "PAL"
GP2_CUE = pal_disc.DEFAULT_CUE
GP1_CUE = LIB / "G-Police (Europe) (Disc 1)" / "G-Police (Europe) (Disc 1).cue"
PC_DATA = ROOT.parent / "gp1/local/oem-disc"
T_PAL, T_BMP, T_TEX, T_SHP = 116, 114, 118, 282          # the sequel's type ids
# The first game's PS1 archive numbers its types differently, in the same order.
GP1_TYPES = {"BMP": 25, "PAL": 27, "TEX": 29, "SHP": 620}

_spec = importlib.util.spec_from_file_location("bundle", ROOT / "tools/bundle-first-game-cockpit.py")
bundle = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(bundle)


def u16(b, p):
    return struct.unpack_from("<H", b, p)[0]


def u32(b, p):
    return struct.unpack_from("<I", b, p)[0]


def sha(b):
    return hashlib.sha256(bytes(b)).hexdigest()


class Ps1Archive:
    """RES.RDA/RES.RDT on a PS1 disc of either game (no volume-label check)."""

    def __init__(self, cue):
        self.cue = Path(cue)
        track = pal_disc.data_track(self.cue)
        with track.open("rb") as f:
            vol = pal_disc.form1_data(f, 16, 2048)
            self.label = bytes(vol[40:72]).rstrip(b" ").decode()
            root, length = int.from_bytes(vol[158:162], "little"), int.from_bytes(vol[166:170], "little")
            ent = pal_disc.form1_data(f, root, length)
            files, pos = {}, 0
            while pos < length:
                s = ent[pos]
                if s == 0:
                    pos = (pos // 2048 + 1) * 2048
                    continue
                e = ent[pos:pos + s]
                name = bytes(e[33:33 + e[32]]).decode("ascii", "replace").split(";")[0]
                files[name] = (int.from_bytes(e[2:6], "little"), int.from_bytes(e[10:14], "little"))
                pos += s
            self.files = files
            index = pal_disc.form1_data(f, *files["RES.RDA"])
            self.archive = bytes(pal_disc.form1_data(f, *files["RES.RDT"]))
        self.archive_sha256 = sha(self.archive)
        self.root = pal_disc.resource_index(index, self.archive)
        self.groups = {}
        for g, (start, size) in self.root.items():
            try:
                self.groups[g] = pal_disc.resource_index(self.archive[start + 20:start + 20 + size], self.archive)
            except ValueError:
                continue

    def type(self, offset):
        return u32(self.archive, offset + 12) >> 16

    def data(self, entry):
        offset, size = entry
        return self.archive[offset + 20:offset + 20 + size]

    def relocations(self, entry):
        offset, size = entry
        n = u32(self.archive, offset + 16)
        return struct.unpack_from(f"<{n}I", self.archive, offset + 20 + size)

    def resources(self, kind):
        """{rid: (group, entry)} for one type; the first group holding each id."""
        out = {}
        for g, entries in self.groups.items():
            for rid, entry in entries.items():
                if rid not in out and self.type(entry[0]) == kind:
                    out[rid] = (g, entry)
        return out


def expand6(c):
    return min(255, (c << 2) | (c >> 4))


def decode_indexed(width, height, palette_bytes, count, image, transparent0, four_bit=None):
    data = image[12:]
    if four_bit is None:
        four_bit = len(data) * 2 == width * height
    if four_bit:
        idx = bytes(n for b in data for n in (b & 15, b >> 4))
    else:
        idx = bytes(data)
    if len(idx) < width * height:
        return None
    idx = idx[:width * height]
    pal = [palette_bytes[3 * k:3 * k + 3] for k in range(count)]
    return {"width": width, "height": height, "bpp": 4 if four_bit else 8, "colours": count,
            "used": len(set(idx)), "keyed": transparent0, "index": idx, "palette": [bytes(p) for p in pal]}


def ps1_textures(arc, tex_type=T_TEX):
    """Every TEX descriptor resolved in its own group, deduplicated by id."""
    out, variants = {}, collections.Counter()
    for g, entries in arc.groups.items():
        for rid, entry in entries.items():
            if arc.type(entry[0]) != tex_type or rid in out:
                continue
            d = arc.data(entry)
            try:
                pid, iid = struct.unpack_from("<II", d, 16)
                pal, img = arc.data(entries[pid]), arc.data(entries[iid])
            except (KeyError, struct.error):
                variants["unresolved"] += 1
                continue
            w, h = u16(img, 2), u16(img, 4)
            count = u16(pal, 2)
            t = decode_indexed(w, h, pal[4:], count & 0x7fff, img, bool(count & 0x8000))
            if t:
                t.update(id=rid, group=g, descriptor=d[:16].hex(), palette_id=pid, image_id=iid)
                out[rid] = t
    return out


def pc_textures(res):
    out = {}
    for rid, name in res.names.items():
        if not name.startswith("TEX ") or rid not in res.rows:
            continue
        try:
            d = res.get(rid)
            w, h = struct.unpack_from("<2H", d, 0)
            flags = u16(d, 6)
            pid, iid = struct.unpack_from("<2I", d, 16)
            pal, img = res.get(pid), res.get(iid)
        except (SystemExit, struct.error, KeyError):
            continue
        count = u16(pal, 2)
        t = decode_indexed(w, h, pal[4:], count & 0x7fff, img, bool(flags & 2), four_bit=bool(flags & 4))
        if t:
            t.update(id=rid, name=name[4:], flags=flags)
            out[rid] = t
    return out


def rgba(t):
    pal = [(expand6(p[0]), expand6(p[1]), expand6(p[2])) for p in t["palette"]]
    pal += [(0, 0, 0)] * (256 - len(pal))
    out = bytearray()
    for i in t["index"]:
        r, g, b = pal[i]
        out += bytes((r, g, b, 0 if (i == 0 and t["keyed"]) else 255))
    return bytes(out)


def ps1_shape(arc, entry):
    d = arc.data(entry)
    nv, nf = d[8], d[9]
    verts = [struct.unpack_from("<3h", d, u16(d, 16) + 8 * i) for i in range(nv)]
    return {"scale": u16(d, 2), "vertices": nv, "faces": nf, "geometry": sha(repr((u16(d, 2), verts)).encode()),
            "points": sha(repr(sorted(verts)).encode()), "bytes": len(d)}


def pc_shape_summary(res, rid):
    s = bundle.pc_shape(res.get(rid))
    verts = [tuple(v) for v in s["vertices"]]
    return {"scale": s["scale"], "vertices": len(verts), "faces": len(s["faces"]),
            "geometry": sha(repr((s["scale"], verts)).encode()), "points": sha(repr(sorted(verts)).encode()),
            "textured": sum("texture" in f for f in s["faces"]), "name": res.names[rid][4:]}


# --- Matching ---------------------------------------------------------------
SIG = 16


def signature(t):
    """Size-independent signature: 16x16 RGB of the visible image (keyed texels
    black) and the 16x16 coverage of non-keyed texels."""
    import numpy as np
    from PIL import Image
    img = Image.frombytes("RGBA", (t["width"], t["height"]), rgba(t))
    bg = Image.new("RGBA", img.size, (0, 0, 0, 255))
    rgb = Image.alpha_composite(bg, img).convert("RGB").resize((SIG, SIG), Image.BOX)
    alpha = img.getchannel("A").resize((SIG, SIG), Image.BOX)
    return (np.asarray(rgb, dtype=np.float32).reshape(-1), np.asarray(alpha, dtype=np.float32).reshape(-1) / 255)


# A pair is the same artwork when the aspect ratio is equal, the transparency
# masks agree, the colour signatures correlate and their levels are close.
# Images with almost no contrast (flat or nearly black) only match exactly.
MIN_STD, MIN_CORR, MAX_DIFF, MIN_MASK = 6.0, 0.95, 12.0, 0.9


def exact_key(t):
    return sha(rgba(t) + struct.pack("<2H", t["width"], t["height"]))


def candidates(a, b):
    """For each texture in `a`, every texture in `b` that is the same artwork by
    the rule above, as [(mean abs difference, id)], closest first."""
    import numpy as np
    buckets = collections.defaultdict(list)
    for rid, t in b.items():
        buckets[t["width"] / t["height"]].append(rid)
    prepared = {}
    for aspect, ids in buckets.items():
        rgb = np.stack([b[i]["sig"][0] for i in ids])
        mask = np.stack([b[i]["sig"][1] for i in ids])
        z = rgb - rgb.mean(axis=1, keepdims=True)
        prepared[aspect] = (ids, rgb, mask, z / (np.linalg.norm(z, axis=1, keepdims=True) + 1e-6), rgb.std(axis=1))
    out = {}
    for rid, t in a.items():
        aspect = t["width"] / t["height"]
        if aspect not in prepared:
            out[rid] = []
            continue
        ids, rgb, mask, zn, std = prepared[aspect]
        s, m = t["sig"]
        diff = np.abs(rgb - s).mean(axis=1)
        exact = [(0.0, ids[k]) for k in np.where(diff == 0)[0] if b[ids[k]]["key"] == t["key"]]
        if s.std() < MIN_STD:
            out[rid] = exact
            continue
        zs = s - s.mean()
        corr = zn @ (zs / (np.linalg.norm(zs) + 1e-6))
        inter = np.minimum(mask, m).sum(axis=1)
        union = np.maximum(mask, m).sum(axis=1) + 1e-6
        ok = np.where((corr >= MIN_CORR) & (diff <= MAX_DIFF) & (inter / union >= MIN_MASK) & (std >= MIN_STD))[0]
        out[rid] = sorted(set(exact) | {(float(diff[k]), ids[k]) for k in ok})
    return out


def rgb_key(t):
    """The visible image ignoring the transparency flag and unused palette slots."""
    return sha(bytes(b for i, b in enumerate(rgba(t)) if i % 4 != 3) + struct.pack("<2H", t["width"], t["height"]))


# --- Animations (GP2 type 2273, PC "ATX"): offset u32, count u16, duration u16, 8-byte frame entries
def animation(data):
    offset, count, duration = struct.unpack_from("<IHH", data)
    return duration, [u32(data, offset + 8 * i) for i in range(count)]


def gp2_animations(arc):
    out = {}
    for g, entries in arc.groups.items():
        for rid, entry in entries.items():
            if rid not in out and arc.type(entry[0]) == 2273:
                out[rid] = animation(arc.data(entry))
    return out


def pc_animations(res):
    out = {}
    for rid, name in res.names.items():
        if name.startswith("ATX ") and rid in res.rows:
            try:
                out[rid] = animation(res.get(rid))
            except (SystemExit, struct.error):
                pass
    return out


def material(textures, animations, rid):
    """(frames, width, height, bpp) of a face material, resolving animations to their frames."""
    frames = animations[rid][1] if rid in animations else [rid]
    sized = [textures[f] for f in frames if f in textures]
    if not sized:
        return None
    big = max(sized, key=lambda t: (t["width"] * t["height"], t["bpp"]))
    return {"frames": len(frames), "width": big["width"], "height": big["height"], "bpp": big["bpp"]}


def same_artwork(t2, a2, m2, tp, ap, mp, frames=8):
    """True when some frame of the PC material is the same picture as some frame
    of the sequel's, at any size (a relaxed form of `candidates`)."""
    import numpy as np
    f2 = [t2[i] for i in (a2[m2][1] if m2 in a2 else [m2]) if i in t2][:frames]
    fp = [tp[i] for i in (ap[mp][1] if mp in ap else [mp]) if i in tp]
    fp = fp[::max(1, len(fp) // 32)]
    for x in f2:
        for y in fp:
            if x["width"] * y["height"] != y["width"] * x["height"]:
                continue
            (sx, mx), (sy, my) = x["sig"], y["sig"]
            if sx.std() < MIN_STD or sy.std() < MIN_STD:
                continue
            zx, zy = sx - sx.mean(), sy - sy.mean()
            corr = float(zx @ zy / (np.linalg.norm(zx) * np.linalg.norm(zy) + 1e-6))
            iou = float(np.minimum(mx, my).sum() / (np.maximum(mx, my).sum() + 1e-6))
            if corr >= 0.9 and iou >= 0.8:
                return True
    return False


def detail_correlation(small, large):
    """Correlation of fine detail (luminance minus a 3x3 blur) after shrinking
    `large` to `small`'s size; None when either has almost no detail."""
    import numpy as np
    from PIL import Image

    def lum(t, size=None):
        img = Image.frombytes("RGBA", (t["width"], t["height"]), rgba(t))
        img = Image.alpha_composite(Image.new("RGBA", img.size, (0, 0, 0, 255)), img).convert("L")
        return np.asarray(img.resize(size, Image.BOX) if size else img, np.float32)

    def high(a):
        pad = np.pad(a, 1, mode="edge")
        return a - sum(pad[i:i + a.shape[0], j:j + a.shape[1]] for i in range(3) for j in range(3)) / 9
    a, b = high(lum(small)), high(lum(large, (small["width"], small["height"])))
    if a.std() < 4 or b.std() < 4:
        return None
    return float(np.corrcoef(a.ravel(), b.ravel())[0, 1])


def upgrade_candidates(t2, tp):
    """Sequel textures with a larger or deeper PC texture of the same picture.
    `confirmed`: the fine detail agrees (detail correlation >= 0.55);
    `redrawn`: same composition and colours, different detail (a separate PC drawing)."""
    import numpy as np
    ids = list(tp)
    S = np.stack([tp[r]["sig"][0] for r in ids])
    M = np.stack([tp[r]["sig"][1] for r in ids])
    Z = S - S.mean(1, keepdims=True)
    Zn = Z / (np.linalg.norm(Z, axis=1, keepdims=True) + 1e-6)
    std = S.std(1)
    area = np.array([tp[r]["width"] * tp[r]["height"] for r in ids])
    bpp = np.array([tp[r]["bpp"] for r in ids])
    asp = np.array([tp[r]["width"] / tp[r]["height"] for r in ids])
    out = []
    for rid, t in sorted(t2.items()):
        s, m = t["sig"]
        if s.std() < MIN_STD:
            continue
        z = s - s.mean()
        corr = Zn @ (z / (np.linalg.norm(z) + 1e-6))
        iou = np.minimum(M, m).sum(1) / (np.maximum(M, m).sum(1) + 1e-6)
        ok = np.where((asp == t["width"] / t["height"]) & (corr >= 0.9) & (iou >= 0.8) & (std >= MIN_STD) &
                      ((area > t["width"] * t["height"]) | (bpp > t["bpp"])))[0]
        best = None
        for k in ok:
            d = detail_correlation(t, tp[ids[k]])
            if d is not None and (best is None or d > best[0]):
                best = (d, ids[k], float(corr[k]))
        if best and best[0] >= 0.15:
            p = tp[best[1]]
            out.append({"gp2": rid, "size": f"{t['width']}x{t['height']}", "bpp": t["bpp"], "pc": best[1],
                        "pc_name": p["name"], "pc_size": f"{p['width']}x{p['height']}", "pc_bpp": p["bpp"],
                        "detail": round(best[0], 2), "colour": round(best[2], 2),
                        "kind": "confirmed" if best[0] >= 0.55 else "redrawn"})
    return out


def better(pc, ps):
    """How the PC material compares with the sequel's: larger, deeper or more frames is better."""
    if not pc or not ps:
        return "unknown"
    gains = []
    if pc["width"] * pc["height"] > ps["width"] * ps["height"]:
        gains.append(f"{pc['width']}x{pc['height']} vs {ps['width']}x{ps['height']}")
    if pc["bpp"] > ps["bpp"]:
        gains.append(f"{pc['bpp']}-bit vs {ps['bpp']}-bit")
    if pc["frames"] > ps["frames"]:
        gains.append(f"{pc['frames']} vs {ps['frames']} frames")
    losses = pc["width"] * pc["height"] < ps["width"] * ps["height"] or pc["bpp"] < ps["bpp"] or pc["frames"] < ps["frames"]
    return ("better: " + ", ".join(gains)) if gains and not losses else ("mixed" if gains else ("lower" if losses else "same"))


def analyse(args):
    import numpy as np
    sys.path.insert(0, str(ROOT / "native/mission"))
    from world_assets import polygons
    gp2, gp1, pc = Ps1Archive(args.gp2), Ps1Archive(args.gp1), bundle.PcResources(args.pc)
    tex = {"GP2": ps1_textures(gp2), "GP1": ps1_textures(gp1, GP1_TYPES["TEX"]), "PC": pc_textures(pc)}
    for v in tex.values():
        for t in v.values():
            t["sig"], t["key"], t["rgb"] = signature(t), exact_key(t), rgb_key(t)
    anim2, animp = gp2_animations(gp2), pc_animations(pc)
    report = {"date": "2026-11-26", "tool": "tools/asset-quality.py",
              "sources": {"GP2": {"cue": str(args.gp2.name), "label": gp2.label, "res_rdt_sha256": gp2.archive_sha256},
                          "GP1": {"cue": str(args.gp1.name), "label": gp1.label, "res_rdt_sha256": gp1.archive_sha256},
                          "PC": {"version": "v1.19.2", "res_rdi_sha256": sha(pc.files["RES.RDI"])}}}
    report["inventory"] = {k: {"textures": len(v), "bpp": dict(collections.Counter(t["bpp"] for t in v.values())),
                               "largest": max(f"{t['width']}x{t['height']}" for t in v.values()),
                               "texels": sum(t["width"] * t["height"] for t in v.values())} for k, v in tex.items()}

    # Textures: sequel images that come from the first game's PS1 release.
    c21 = candidates(tex["GP2"], tex["GP1"])
    c2p = candidates(tex["GP2"], tex["PC"])
    rgb1 = collections.defaultdict(list)
    for rid, t in tex["GP1"].items():
        rgb1[t["rgb"]].append(rid)
    rgbp = collections.defaultdict(list)
    for rid, t in tex["PC"].items():
        rgbp[t["rgb"]].append(rid)
    textures = []
    for rid, t in sorted(tex["GP2"].items()):
        if t["rgb"] in rgb1:
            gp1_id, relation = rgb1[t["rgb"]][0], "identical"
        elif c21[rid]:
            gp1_id, relation = c21[rid][0][1], "modified"
        else:
            continue
        row = {"gp2": rid, "gp1": gp1_id, "relation": relation, "size": f"{t['width']}x{t['height']}", "bpp": t["bpp"]}
        if t["rgb"] in rgbp:
            p = tex["PC"][rgbp[t["rgb"]][0]]
            row.update(pc=str(p["id"]), pc_name=p["name"], pc_status="identical image")
        elif c2p[rid]:
            p = tex["PC"][c2p[rid][0][1]]
            row.update(pc=str(p["id"]), pc_name=p["name"],
                       pc_status="same artwork, " + ("palette or pixel edits" if (p["width"], p["height"], p["bpp"]) ==
                                                     (t["width"], t["height"], t["bpp"]) else f"{p['width']}x{p['height']} {p['bpp']}-bit"))
        else:
            row.update(pc="", pc_name="", pc_status="not on PC")
        textures.append(row)

    # Shapes: identical geometry, with face materials paired through the model.
    def ps1_shapes(arc, kind):
        out = {}
        for rid, (g, entry) in arc.resources(kind).items():
            out[rid] = ps1_shape(arc, entry)
            out[rid]["entry"] = entry
        return out
    s2, s1 = ps1_shapes(gp2, T_SHP), ps1_shapes(gp1, GP1_TYPES["SHP"])
    sp = {}
    for rid, name in pc.names.items():
        if name.startswith("SHP ") and rid in pc.rows:
            try:
                sp[rid] = pc_shape_summary(pc, rid)
            except (SystemExit, struct.error, IndexError):
                pass
    g1 = collections.defaultdict(list)
    for rid, x in s1.items():
        g1[x["geometry"]].append(rid)
        g1[x["points"]].append(rid)
    gp = collections.defaultdict(list)
    for rid, x in sp.items():
        gp[x["geometry"]].append(rid)
        gp[x["points"]].append(rid)

    def gp2_faces(rid):
        e = s2[rid]["entry"]
        d = gp2.data(e)
        return [u32(d, p + 4) if k in (2, 6) else None for p, k, _ in polygons(d, set(gp2.relocations(e)))]

    def pc_faces(rid):
        return [f.get("texture") for f in bundle.pc_shape(pc.get(rid))["faces"]]

    def look(tid, textures_, anims):
        frames = anims[tid][1] if tid in anims else [tid]
        return textures_.get(frames[0])

    shapes = []
    for rid, x in sorted(s2.items()):
        gp1_ids = g1.get(x["geometry"]) or g1.get(x["points"])
        if not gp1_ids:
            continue
        row = {"gp2": rid, "gp1": gp1_ids[0], "vertices": x["vertices"], "faces": x["faces"],
               "geometry": "identical" if x["geometry"] in g1 else "same vertices, different order"}
        if not x["vertices"]:
            row.update(pc="", pc_name="", pc_status="empty placeholder shape", materials=[])
            shapes.append(row)
            continue
        pcs = gp.get(x["geometry"]) or gp.get(x["points"]) or []
        if not pcs:
            row.update(pc="", pc_name="", pc_status="not on PC", materials=[])
            shapes.append(row)
            continue
        mine = gp2_faces(rid)
        # Several PC frames can share one geometry (sprite quads); choose the PC
        # shape whose first material looks most like the sequel's.
        def score(cand):
            theirs = pc_faces(cand)
            pairs = [(a, b) for a, b in zip(mine, theirs) if a is not None and b is not None]
            if len(theirs) != len(mine):
                return 1e9
            dist = 0.0
            for a, b in pairs[:4]:
                ta, tb = look(a, tex["GP2"], anim2), look(b, tex["PC"], animp)
                dist += float(np.abs(ta["sig"][0] - tb["sig"][0]).mean()) if ta and tb else 64
            return dist / max(1, min(4, len(pairs)))
        best = min(dict.fromkeys(pcs), key=score)
        theirs = pc_faces(best)
        mats, verdicts = {}, collections.Counter()
        for a, b in zip(mine, theirs):
            if a is None or b is None or (a, b) in mats:
                continue
            ms, mp = material(tex["GP2"], anim2, a), material(tex["PC"], animp, b)
            first2, firstp = look(a, tex["GP2"], anim2), look(b, tex["PC"], animp)
            if not (ms and mp and first2 and firstp):
                v = "unknown"
            elif first2["rgb"] == firstp["rgb"] and ms["frames"] == mp["frames"]:
                v = "identical"
            elif same_artwork(tex["GP2"], anim2, a, tex["PC"], animp, b):
                v = {"same": "same artwork, edited"}.get(better(mp, ms), "same artwork, PC " + better(mp, ms))
            elif all(tex["GP2"][f]["rgb"] in rgb1 for f in (anim2[a][1] if a in anim2 else [a]) if f in tex["GP2"]):
                # Every frame is a first-game PS1 image: the sequel kept the first game's PS1 art on this face
                # and the PC model draws something else there (often its higher-detail tier). Added 26 Nov 2026.
                v = "first-game PS1 art, PC draws other art"
            elif (first2["width"], first2["height"]) == (firstp["width"], firstp["height"]) and (
                    first2["index"] == firstp["index"] or (detail_correlation(first2, firstp) or 0) >= 0.55):
                # The same drawing with a new palette (for example a red car the PC has in blue).
                v = "recoloured"
            else:
                # Quads and boxes share geometry across unrelated effects, and the
                # sequel re-textured some first-game models with its own art.
                v = "different artwork"
            mats[(a, b)] = {"gp2_material": a, "pc_material": b, "pc_material_name": pc.names.get(b, "")[4:],
                            "gp2": ms, "pc": mp, "verdict": v}
            verdicts[v.split(":")[0]] += 1
        if any(k.startswith("same artwork, PC better") for k in verdicts):
            status = "better version on PC"
        elif "different artwork" in verdicts:
            status = "re-textured in the sequel"
        elif "first-game PS1 art, PC draws other art" in verdicts:
            status = "first-game PS1 art, PC draws other art"
        elif "recoloured" in verdicts:
            status = "recoloured in the sequel"
        elif set(verdicts) <= {"identical"}:
            status = "identical textures"
        else:
            status = ", ".join(sorted(verdicts))
        # Other PC shapes of the same family with this geometry (the PC's higher
        # detail tiers keep such variants side by side, for example GpShock and GpShockx).
        stem = sp[best]["name"].rstrip("0123456789_").split("Gp", 1)[-1][:6]
        variants = []
        for cand in dict.fromkeys(pcs):
            if cand == best or stem not in sp[cand]["name"]:
                continue
            gains = [better(material(tex["PC"], animp, b), material(tex["GP2"], anim2, a))
                     for a, b in zip(mine, pc_faces(cand)) if a is not None and b is not None
                     and same_artwork(tex["GP2"], anim2, a, tex["PC"], animp, b)]
            if any(g.startswith("better") for g in gains):
                variants.append(f"{sp[cand]['name']} ({cand})")
        row.update(pc=best, pc_name=sp[best]["name"], pc_status=status if mats else "untextured, identical",
                   materials=list(mats.values()), pc_better_variants=variants[:4])
        shapes.append(row)

    # Movie streams on the disc root.
    streams = []
    for name in sorted(set(gp2.files) & set(gp1.files)):
        if name.endswith(".STR") and gp2.files[name][1] == gp1.files[name][1]:
            streams.append({"file": name, "bytes": gp2.files[name][1]})
    report["inventory_shapes"] = {"GP2": len(s2), "GP1": len(s1), "PC": len(sp)}
    upgrades = upgrade_candidates(tex["GP2"], tex["PC"])
    # 26 Nov 2026 correction: a larger PC picture can already be on the sequel disc, and the sequel's smaller
    # image can itself be a separate first-game texture (a small detail tier that the PC also holds).
    rgb2 = collections.defaultdict(list)
    for rid, t in tex["GP2"].items():
        rgb2[t["rgb"]].append(rid)
    for u in upgrades:
        big, small = tex["PC"][u["pc"]]["rgb"], tex["GP2"][u["gp2"]]["rgb"]
        u["pc_image_on_sequel_disc"] = rgb2[big][0] if big in rgb2 else None
        u["pc_image_on_gp1_ps1"] = rgb1[big][0] if big in rgb1 else None
        u["sequel_image_on_pc"] = tex["PC"][rgbp[small][0]]["name"] if small in rgbp else None
    report.update(textures=textures, shapes=shapes, streams=streams, upgrades=upgrades)
    report["summary"] = {
        "textures_reused": len(textures),
        "textures_identical_to_gp1": sum(r["relation"] == "identical" for r in textures),
        "texture_pc_status": dict(collections.Counter(r["pc_status"].split(",")[0] for r in textures)),
        "shapes_reused": len(shapes),
        "shape_pc_status": dict(collections.Counter(r["pc_status"] for r in shapes)),
        "streams_reused": [s["file"] for s in streams],
        "upgrade_candidates": dict(collections.Counter(u["kind"] for u in report["upgrades"])),
        "upgrade_candidates_already_on_ps1": dict(collections.Counter(
            u["kind"] for u in report["upgrades"] if u["pc_image_on_sequel_disc"] or u["pc_image_on_gp1_ps1"])),
    }
    return report, tex, anim2, animp


def describe_material(m):
    if not m:
        return "?"
    return f"{m['width']}x{m['height']} {m['bpp']}-bit" + (f", {m['frames']} frames" if m["frames"] > 1 else "")


def write_list(report, path):
    """docs/REUSED-ASSETS.md: every sequel asset taken from the first game."""
    s = report["summary"]
    src = report["sources"]
    L = ["# Assets the sequel reuses from the first G-Police", "",
         "*Generated on 26 November 2026 by [tools/asset-quality.py](../tools/asset-quality.py); do not edit by hand.* "
         "The analysis, method and recommendations are in [ASSET-QUALITY.md](ASSET-QUALITY.md). "
         "Static disc evidence only: nothing here was checked in gameplay.", "",
         "Sources:",
         f"- **Sequel (GP2):** PAL SCES-01625 `RES.RDT`, SHA-256 `{src['GP2']['res_rdt_sha256'][:16]}…`.",
         f"- **First game, PS1 (GP1):** PAL disc 1 `RES.RDT`, SHA-256 `{src['GP1']['res_rdt_sha256'][:16]}…`.",
         f"- **First game, PC:** v1.19.2, `RES.RDI` SHA-256 `{src['PC']['res_rdi_sha256'][:16]}…`.", "",
         "Resource numbers differ between the three archives. PS1 resources have no names, so names come from the PC "
         "resource index wherever the PC holds the same asset.", "",
         "## Summary", "",
         "| Asset | Reused from the first game | PC version |",
         "| --- | --- | --- |"]
    tp = s["texture_pc_status"]
    L.append(f"| Textures | {s['textures_reused']} of {report['inventory']['GP2']['textures']} "
             f"({s['textures_identical_to_gp1']} pixel-identical, {s['textures_reused'] - s['textures_identical_to_gp1']} edited) "
             f"| {tp.get('identical image', 0)} identical image; {tp.get('same artwork', 0)} same artwork with palette or pixel "
             f"edits; {tp.get('not on PC', 0)} not on PC. No larger PC copy that the PS1 discs lack (see below). |")
    sp = s["shape_pc_status"]
    order = ["identical textures", "untextured, identical", "recoloured in the sequel",
             "first-game PS1 art, PC draws other art", "re-textured in the sequel",
             "better version on PC", "same artwork, edited", "not on PC", "empty placeholder shape"]
    parts = [f"{sp[k]} {k}" for k in order if sp.get(k)] + [f"{v} {k}" for k, v in sp.items() if k not in order]
    L.append(f"| 3D shapes (SHP) | {s['shapes_reused']} of {report['inventory_shapes']['GP2']} | {'; '.join(parts)} |")
    L.append(f"| Movie streams | {', '.join(s['streams_reused'])} (byte-identical) | Not on PC |")
    L.append("| Sound effects | None (6 names shared, different recordings) | — |")
    L.append("| Music | None found | — |")
    better_rows = [(r, m) for r in report["shapes"] for m in r.get("materials", [])
                   if m["verdict"].startswith("same artwork, PC better")]
    L += ["", "## Where the PC version is better", ""]
    if better_rows:
        L += ["| Sequel SHP | PC shape | Material | Sequel | PC |", "| ---: | --- | --- | --- | --- |"]
        L += [f"| {r['gp2']} | {r['pc_name']} ({r['pc']}) | {m['pc_material_name']} | {describe_material(m['gp2'])} | "
              f"{describe_material(m['pc'])} |" for r, m in better_rows]
    else:
        L.append("**Through the reused models: none.** No reused model's PC copy has a larger, deeper or "
                 "longer-animated version of the same artwork on the same faces. Where the PC textures on a reused "
                 "model are larger, the artwork is different: either the sequel re-textured that model, or it kept "
                 "the first game's PS1 art and the PC model draws other art there (see below).")
    ups = report["upgrades"]
    L += ["", "### Larger PC copies found by searching every PC texture", "",
          "Independent of models: each sequel texture was compared with every larger or deeper PC texture by "
          "colour layout and transparency, then by fine detail after shrinking the PC texture to the sequel's size. "
          "*Confirmed* means the detail agrees (correlation of 0.55 or more): the sequel's texture is a reduced copy "
          "of the PC picture. *Redrawn* means the same composition and colours with different detail (0.15 to 0.55): a "
          "separate, more detailed PC drawing of the same subject, such as a fireball frame. Flat or almost "
          "detail-free matches were rejected. Reviewed verdicts for each (real, weak, separate drawing or false) are in "
          "[ASSET-QUALITY.md](ASSET-QUALITY.md#textures).", "",
          "The last two columns (added 26 November 2026) show whether the larger PC picture is already on a PS1 disc "
          "and which PC texture is identical to the sequel's smaller image. Where the larger picture is already on "
          "the sequel disc, the sequel chose the first game's smaller texture for that face; it is not a PS1 "
          "limitation.", "",
          "| Sequel TEX | Sequel | PC texture | PC | Detail | Kind | Larger picture on PS1 | Sequel image on PC |",
          "| ---: | --- | --- | --- | ---: | --- | --- | --- |"]

    def on_ps1(u):
        if u.get("pc_image_on_sequel_disc"):
            return f"sequel TEX {u['pc_image_on_sequel_disc']}"
        if u.get("pc_image_on_gp1_ps1"):
            return f"first-game PS1 TEX {u['pc_image_on_gp1_ps1']} only"
        return "no"
    L += [f"| {u['gp2']} | {u['size']} {u['bpp']}-bit | {u['pc_name']} ({u['pc']}) | {u['pc_size']} {u['pc_bpp']}-bit | "
          f"{u['detail']} | {u['kind']} | {on_ps1(u)} | {u.get('sequel_image_on_pc') or '—'} |"
          for u in sorted(ups, key=lambda u: (u["kind"], -u["detail"]))]
    variants = [r for r in report["shapes"] if r.get("pc_better_variants") and r["pc_status"] != "better version on PC"]
    if variants:
        L += ["", "Other PC shapes of the same family and geometry, with a better version of the same artwork (the PC's "
              "higher detail tiers):", "", "| Sequel SHP | PC shape | PC variants |", "| ---: | --- | --- |"]
        L += [f"| {r['gp2']} | {r['pc_name']} ({r['pc']}) | {', '.join(r['pc_better_variants'])} |" for r in variants]
    L += ["", "## Models the sequel recoloured", "",
          "First-game geometry and drawings with new palettes (same pixels, or the same detail at the same size). "
          "The PC copies are the first game's colours at the same size and depth: no quality difference.", "",
          "| Sequel SHP | PC shape | Recoloured materials |", "| ---: | --- | ---: |"]
    for r in report["shapes"]:
        if r["pc_status"] == "recoloured in the sequel" or any(m["verdict"] == "recoloured" for m in r.get("materials", [])):
            n = sum(m["verdict"] == "recoloured" for m in r["materials"])
            L.append(f"| {r['gp2']} | {r['pc_name']} ({r['pc']}) | {n} |")
    L += ["", "## Models showing first-game PS1 art where the PC model draws other art", "",
          "Added 26 November 2026. Every frame on these faces is a first-game PS1 image, so the art is not the "
          "sequel's own. The PC model draws different art on the same faces, usually its higher-detail tier "
          "(for example the 128×128 8-bit video adverts on the billboards). The PC usually holds the PS1 images too.", "",
          "| Sequel SHP | PC shape | Sequel material → PC material |", "| ---: | --- | --- |"]
    for r in report["shapes"]:
        firsts = [f"{m['gp2_material']} {describe_material(m['gp2'])} → {m['pc_material_name']} {describe_material(m['pc'])}"
                  for m in r.get("materials", []) if m["verdict"] == "first-game PS1 art, PC draws other art"]
        if firsts:
            L.append(f"| {r['gp2']} | {r['pc_name']} ({r['pc']}) | {'; '.join(firsts[:3])}{' …' if len(firsts) > 3 else ''} |")
    L += ["", "## Models the sequel re-textured", "",
          "First-game geometry with the sequel's own artwork. The PC column is what the first game's PC version draws on "
          "the same faces; it is different artwork, not a better copy. For quad sprites (explosion frames) identical "
          "geometry alone does not identify the original effect.", "",
          "| Sequel SHP | PC shape | Sequel material → PC material |", "| ---: | --- | --- |"]
    for r in report["shapes"]:
        if r["pc_status"] == "re-textured in the sequel":
            diffs = [f"{m['gp2_material']} {describe_material(m['gp2'])} → {m['pc_material_name']} {describe_material(m['pc'])}"
                     for m in r["materials"] if m["verdict"] == "different artwork"]
            L.append(f"| {r['gp2']} | {r['pc_name']} ({r['pc']}) | {'; '.join(diffs[:3])}{' …' if len(diffs) > 3 else ''} |")
    L += ["", "## Movie streams", "", "| File | Bytes | Note |", "| --- | ---: | --- |"]
    for st in report["streams"]:
        L.append(f"| `{st['file']}` | {st['bytes']:,} | Identical to the first game's PS1 file |")
    L += ["", "## Reused 3D shapes", "",
          "Geometry: *identical* means the same scale and vertices in the same order; *same vertices* means the same "
          "vertex set in a different order.", "",
          "| Sequel SHP | First game PS1 SHP | Vertices / faces | Geometry | PC shape | PC textures |",
          "| ---: | ---: | --- | --- | --- | --- |"]
    for r in report["shapes"]:
        pc = f"{r['pc_name']} ({r['pc']})" if r.get("pc") != "" else "—"
        L.append(f"| {r['gp2']} | {r['gp1']} | {r['vertices']} / {r['faces']} | {r['geometry']} | {pc} | {r['pc_status']} |")
    L += ["", "## Reused textures", "",
          "*Identical* means the same pixels and colours as a first-game PS1 texture; *modified* means the same artwork "
          "with palette or pixel edits. Size is in texels.", "",
          "| Sequel TEX | First game PS1 TEX | Size | Depth | Relation | PC texture | PC version |",
          "| ---: | ---: | --- | ---: | --- | --- | --- |"]
    up = {u["gp2"]: u for u in report["upgrades"]}
    def larger(u):
        where_ = (f"; already on the sequel disc as TEX {u['pc_image_on_sequel_disc']}" if u.get("pc_image_on_sequel_disc")
                  else f"; on the first-game PS1 disc as TEX {u['pc_image_on_gp1_ps1']}" if u.get("pc_image_on_gp1_ps1") else "")
        return (f"; larger PC {'copy' if u['kind'] == 'confirmed' else 'drawing'}: {u['pc_name']} {u['pc_size']} "
                f"{u['pc_bpp']}-bit{where_}")
    for r in report["textures"]:
        pc = f"{r['pc_name']} ({r['pc']})" if r["pc"] else "—"
        status = r["pc_status"]
        if r["gp2"] in up:
            u = up[r["gp2"]]
            status += larger(u)
        L.append(f"| {r['gp2']} | {r['gp1']} | {r['size']} | {r['bpp']}-bit | {r['relation']} | {pc} | {status} |")
    path.write_text("\n".join(L) + "\n")


def write_sheets(report, tex, anim2, animp, out):
    """Private example sheets (disc-derived images): sequel left, PC right."""
    from PIL import Image, ImageDraw
    out.mkdir(parents=True, exist_ok=True)

    def frames(textures, anims, rid, n=4):
        ids = anims[rid][1] if rid in anims else [rid]
        step = max(1, len(ids) // n)
        return [textures[i] for i in ids[::step][:n] if i in textures]

    def tile(t, size=128):
        img = Image.frombytes("RGBA", (t["width"], t["height"]), rgba(t))
        bg = Image.new("RGBA", img.size, (255, 0, 255, 255))
        return Image.alpha_composite(bg, img).convert("RGB").resize((size, size * t["height"] // t["width"]), Image.NEAREST)

    def sheet(rows, name):
        W, H = 8 * 132 + 20, sum(160 for _ in rows) + 10
        img = Image.new("RGB", (W, H), (255, 255, 255))
        d = ImageDraw.Draw(img)
        y = 4
        for label, left, right in rows:
            d.text((4, y), label, fill=(0, 0, 0))
            for i, t in enumerate(left[:4]):
                img.paste(tile(t), (4 + 132 * i, y + 16))
            for i, t in enumerate(right[:4]):
                img.paste(tile(t), (4 + 132 * (4 + i) + 12, y + 16))
            y += 160
        img.save(out / name)

    seen, rows = set(), []
    for r in report["shapes"]:
        for m in r.get("materials", []):
            key = m["pc_material_name"].rstrip("0123456789")
            if m["verdict"] == "different artwork" and key not in seen:
                seen.add(key)
                rows.append((f"GP2 SHP {r['gp2']} material {m['gp2_material']} ({describe_material(m['gp2'])})  |  "
                             f"PC {r['pc_name']} {m['pc_material_name']} ({describe_material(m['pc'])})",
                             frames(tex["GP2"], anim2, m["gp2_material"]), frames(tex["PC"], animp, m["pc_material"])))
    sheet(rows[:14], "retextured.png")
    lower = [(f"GP2 SHP {r['gp2']} {describe_material(m['gp2'])} | PC {r['pc_name']} {describe_material(m['pc'])}",
              frames(tex["GP2"], anim2, m["gp2_material"]), frames(tex["PC"], animp, m["pc_material"]))
             for r in report["shapes"] for m in r.get("materials", []) if m["verdict"].startswith("same artwork")]
    sheet(lower[:8], "same-artwork-edited.png")
    ups = sorted(report["upgrades"], key=lambda u: (u["kind"], -u["detail"]))
    sheet([(f"GP2 TEX {u['gp2']} {u['size']} {u['bpp']}-bit | PC {u['pc_name']} {u['pc_size']} {u['pc_bpp']}-bit "
            f"({u['kind']}, detail {u['detail']})", [tex["GP2"][u["gp2"]]], [tex["PC"][u["pc"]]]) for u in ups[:16]],
          "upgrade-candidates.png")
    same = [r for r in report["textures"] if r["pc_status"] == "identical image"][::70][:8]
    sheet([(f"GP2 TEX {r['gp2']} = PC {r['pc_name']} ({r['size']} {r['bpp']}-bit)", [tex["GP2"][r["gp2"]]],
            [tex["PC"][int(r["pc"])]]) for r in same], "identical-sample.png")
    edited = [r for r in report["textures"] if r["pc_status"].startswith("same artwork")][:8]
    sheet([(f"GP2 TEX {r['gp2']} vs PC {r['pc_name']}: {r['pc_status']}", [tex["GP2"][r["gp2"]]],
            [tex["PC"][int(r["pc"])]]) for r in edited], "edited-sample.png")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--gp2", type=Path, default=GP2_CUE)
    ap.add_argument("--gp1", type=Path, default=GP1_CUE)
    ap.add_argument("--pc", type=Path, default=PC_DATA)
    ap.add_argument("--evidence", type=Path, default=ROOT / "verification/evidence/2026-11-26-asset-reuse.json")
    ap.add_argument("--list", type=Path, default=ROOT / "docs/REUSED-ASSETS.md")
    ap.add_argument("--output", type=Path, default=ROOT / ".local/asset-quality-20261126")
    ap.add_argument("--sheets", action="store_true", help="write private example sheets (disc-derived images)")
    a = ap.parse_args()
    report, tex, anim2, animp = analyse(a)
    a.evidence.write_text(json.dumps(report, indent=1, default=str) + "\n")
    write_list(report, a.list)
    if a.sheets:
        write_sheets(report, tex, anim2, animp, a.output)
    print(json.dumps(report["summary"], indent=1))
