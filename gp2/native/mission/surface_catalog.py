#!/usr/bin/env python3
"""Generate the sequel's surface class catalogue (docs/SURFACE-SHADING.md#catalogue).

The reviewed list native/mission/surface_classes.txt gives a surface class
(shared/surface_shading.h) to PAL TEX resources. This script resolves every
row on the owner's PAL disc and writes native/mission/surface_catalog.inc,
which the renderer uses when a mission opens to give each world texture its
class, and the evidence file verification/evidence/2026-12-22-surface-catalog.json
(stage 2; the stage 0 file of 20 December is kept as history).
Textures not listed are class 0.

A row is keyed as the bloom catalogue keys textures (native/mission/
bloom_catalog.py, docs/BLOOM.md): TEX number, width, height and the FNV-64 of
the decoded RGBA image with RGB bytes 0..4 read as 0. The renderer applies a
row only to that exact image.

Rows marked first-game:NAME inherit G-Police's class and review date for the
texture NAME. The generator reads G-Police's list (gp1/scripts/
surface_classes.txt) and the newest of its resolved evidence files
(gp1/evidence/surface-catalog-*.json) that was made from that list, as data, and checks that the class and date agree, that
G-Police's row is confirmed and that the image is the same: the sequel decodes
6-bit palette values c as (c << 2) | (c >> 4) and G-Police as c * 4, so the
sequel's RGB bytes are compared with their low two bits cleared. Without
G-Police's files this cross-check is skipped and reported; the catalogue
itself does not depend on them. Neither game's build reads this script.

Errors: a malformed row, a repeated TEX, a TEX no world on the disc holds or
whose image differs between worlds, a first-game row that does not match, and
two listed textures with the same image and different classes.

  surface_catalog.py             write surface_catalog.inc and the evidence file
  surface_catalog.py --check     regenerate in memory and compare with the committed
                                 catalogue; exit 1 if it differs. Without the disc only
                                 the list digest and the table's order are checked, and
                                 the exit status is 77 (skipped).
  surface_catalog.py --sheet [DIR]
                                 draw a contact sheet of every listed texture and of
                                 ground textures not listed, under gp2/.local (default
                                 gp2/.local/surface-catalog-sheet). Disc-derived: never
                                 publish it.
"""
import argparse
import hashlib
import json
import re
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]                      # gp2/
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(ROOT))

LIST = HERE / "surface_classes.txt"
OUTPUT = HERE / "surface_catalog.inc"
EVIDENCE = ROOT / "verification/evidence/2026-12-22-surface-catalog.json"
FIRST_GAME = ROOT.parent / "gp1"
FIRST_GAME_LIST = "scripts/surface_classes.txt"
FIRST_GAME_EVIDENCE = "evidence/surface-catalog-*.json"   # the newest made from the current list
# Class numbers: shared/surface_shading.h (SURFACE_CLASS_*).
CLASSES = {"none": 0, "matte": 1, "metal": 2, "panes": 3, "dome": 4}
REVIEW = re.compile(r"^(proposed-)?\d{4}-\d{2}-\d{2}$")
TEXTURE_TYPE, MODEL_TYPE = 118, 282
NEAR_PAVEMENT, FAR_PAVEMENT = 0x8581, 0x8481   # world_assets.COMPACT_GROUND, COMPACT_LOD
DEFAULT_GROUP = 4864                            # world_assets.GROUP


def sha(data):
    return hashlib.sha256(data).hexdigest()


def fnv64(rgba):
    """The first game's identity (bloom_catalog.fingerprint)."""
    h = 0xcbf29ce484222325
    for i, byte in enumerate(rgba):
        if i % 4 != 3 and byte <= 4:
            byte = 0
        h = ((h ^ byte) * 0x100000001b3) & 0xffffffffffffffff
    return h


def read_list(path):
    rows, seen = [], {}
    for number, line in enumerate(path.read_text().splitlines(), 1):
        text = line.split("#", 1)[0].strip()
        if not text:
            continue
        fields = text.split()
        ok = len(fields) in (3, 4) and fields[0].isdigit() and fields[1] in CLASSES and REVIEW.match(fields[2])
        if ok and len(fields) == 4:
            ok = re.fullmatch(r"first-game:[a-z0-9_]+", fields[3]) is not None
        if not ok:
            raise SystemExit(f"{path.name}:{number}: expected TEX CLASS REVIEW [first-game:NAME], got {text!r}")
        tex = int(fields[0])
        if tex in seen:
            raise SystemExit(f"{path.name}:{number}: TEX {tex} is already listed on line {seen[tex]}")
        seen[tex] = number
        rows.append(dict(line=number, id=tex, cls=fields[1], review=fields[2],
                         first_game=fields[3].split(":", 1)[1] if len(fields) == 4 else None))
    return rows


def worlds(disc):
    """Every world on the disc: each mission's and movie's group, and the default group."""
    import catalog
    groups = {}
    for m in catalog.catalog(disc) + catalog.movie_catalog(disc):
        groups.setdefault(m.group, f"{m.category} {m.number}")
    if DEFAULT_GROUP in disc.root:
        groups.setdefault(DEFAULT_GROUP, "default group")
    return groups


def scan(disc, rows):
    """Decode each listed TEX in every world that holds it, and find the pavement materials."""
    from presentation_assets import decode_texture
    u16 = lambda d, o: struct.unpack_from("<H", d, o)[0]
    u32 = lambda d, o: struct.unpack_from("<I", d, o)[0]
    listed = {r["id"] for r in rows}
    images, near, far = {}, {}, {}
    for group, label in sorted(worlds(disc).items()):
        resources = disc.group(group)
        types = {rid: u32(disc.archive, header + 12) >> 16 for rid, (header, _) in resources.items()}
        for rid, kind in types.items():
            if kind != MODEL_TYPE:
                continue
            data = disc.resource(group, rid)
            flags = u16(data, 0)
            if flags not in (NEAR_PAVEMENT, FAR_PAVEMENT):
                continue
            for at in range(u16(data, 2), len(data), 16):
                (near if flags == NEAR_PAVEMENT else far).setdefault(u32(data, at), set()).add(group)
        for rid in sorted(listed | set(near) | set(far)):
            if types.get(rid) != TEXTURE_TYPE:
                continue
            w, h, rgba = decode_texture(disc, rid, group)
            if rid in images and images[rid][:3] != (w, h, rgba):
                raise SystemExit(f"TEX {rid} differs between worlds ({images[rid][3]} and {label})")
            images.setdefault(rid, (w, h, rgba, label))
    for r in rows:
        if r["id"] not in images:
            raise SystemExit(f"surface_classes.txt:{r['line']}: no world on the disc holds TEX {r['id']}")
    return images, near, far


def first_game_data(folder):
    """G-Police's resolved surface catalogue, or the reason it is unavailable."""
    listing = folder / FIRST_GAME_LIST
    files = sorted(folder.glob(FIRST_GAME_EVIDENCE), reverse=True)
    if not listing.exists() or not files:
        return None, f"no G-Police list and evidence under {folder}"
    digest = sha(listing.read_bytes())
    for evidence in files:
        data = json.loads(evidence.read_text())
        if data.get("list_sha256") == digest:
            return data, None
    raise SystemExit(f"None of G-Police's {FIRST_GAME_EVIDENCE} was made from its current {FIRST_GAME_LIST}; "
                     "run its scripts/catalog_surfaces.py first")


def as_first_game(rgba):
    """The sequel's RGBA as G-Police decodes the same palette: RGB bytes c * 4."""
    return bytes(b if i % 4 == 3 else b & 0xFC for i, b in enumerate(rgba))


def cross_check(rows, images, first):
    """first-game rows against G-Police's data; also any ground matching a G-Police tile but listed otherwise."""
    by_name = {r["name"]: r for r in first["records"]}
    by_image = {r["raw_rgba_sha256"]: r for r in first["records"]}
    problems, matched = [], 0
    for r in rows:
        w, h, rgba, _ = images[r["id"]]
        same = by_image.get(sha(as_first_game(rgba)))
        if r["first_game"]:
            g = by_name.get(r["first_game"])
            if not g:
                problems.append(f"TEX {r['id']}: G-Police lists no texture {r['first_game']}")
            elif g["review"].startswith("proposed-"):
                problems.append(f"TEX {r['id']}: G-Police's {g['name']} is not confirmed ({g['review']})")
            elif (g["cls"], g["review"]) != (r["cls"], r["review"]):
                problems.append(f"TEX {r['id']}: G-Police gives {g['name']} {g['cls']} {g['review']}, the list {r['cls']} {r['review']}")
            elif sha(as_first_game(rgba)) != g["raw_rgba_sha256"]:
                problems.append(f"TEX {r['id']}: not the same image as G-Police's {g['name']}")
            else:
                matched += 1
        elif same is not None and not same["review"].startswith("proposed-") and same["cls"] != r["cls"]:
            problems.append(f"TEX {r['id']}: the same image as G-Police's {same['name']} ({same['cls']}) but listed {r['cls']}")
    if problems:
        raise SystemExit("first-game cross-check failed:\n  " + "\n  ".join(problems))
    return matched


def build(rows, images):
    """Catalogue rows sorted by TEX; same image with different classes is an error."""
    identity = {}
    out = []
    for r in sorted(rows, key=lambda r: r["id"]):
        w, h, rgba, _ = images[r["id"]]
        key = (fnv64(rgba), w, h)
        if key in identity and identity[key][0] != r["cls"]:
            raise SystemExit(f"TEX {r['id']} has the image of TEX {identity[key][1]} with a different class")
        identity.setdefault(key, (r["cls"], r["id"]))
        out.append(dict(id=r["id"], width=w, height=h, fnv64=f"{key[0]:016x}", rgba_sha256=sha(rgba),
                        cls=r["cls"], review=r["review"], first_game=r["first_game"]))
    return out


def catalogue_text(list_digest, records):
    lines = ["// Generated by native/mission/surface_catalog.py from native/mission/surface_classes.txt; do not edit.",
             "// Surface classes of reviewed world textures (docs/SURFACE-SHADING.md#catalogue); class numbers as in",
             "// shared/surface_shading.h. Every texture not listed is class 0.",
             "// id, width, height, FNV-64 of the RGBA image (RGB 0..4 as 0), class.",
             f"// list sha256 {list_digest}"]
    for r in records:
        origin = f"first game: {r['first_game']}, {r['review']}" if r["first_game"] else r["review"]
        lines.append(f"{{{r['id']},{r['width']},{r['height']},UINT64_C(0x{r['fnv64']}),{CLASSES[r['cls']]}}}, // {r['cls']}, {origin}")
    return "\n".join(lines) + "\n"


def structure_ok(text, list_digest):
    """The checks that need no disc: the list digest and a sorted, unique, bounded table."""
    m = re.search(r"list sha256 ([0-9a-f]{64})", text)
    if not m or m.group(1) != list_digest:
        print("surface catalogue DIFFERS: native/mission/surface_classes.txt changed; run native/mission/surface_catalog.py")
        return False
    ids = [(int(i), int(c)) for i, c in re.findall(r"^\{(\d+),\d+,\d+,UINT64_C\(0x[0-9a-f]{16}\),(\d+)\}", text, re.M)]
    if [i for i, _ in ids] != sorted({i for i, _ in ids}) or not all(0 < c < len(CLASSES) for _, c in ids):
        print("surface catalogue DIFFERS: the table is not sorted, unique and bounded")
        return False
    return True


def sheet(rows, records, images, near, far, out):
    from PIL import Image, ImageDraw
    listed = {r["id"]: r for r in rows}
    ground = sorted((set(near) | set(far)) & set(images))
    inherited = [r["id"] for r in records if r["first_game"]]
    proposed = [r["id"] for r in records if not r["first_game"] and r["review"].startswith("proposed-")]
    confirmed = [r["id"] for r in records if not r["first_game"] and not r["review"].startswith("proposed-")]
    unlisted = [t for t in ground if t not in listed]
    colours = {"none": (150, 150, 150), "matte": (40, 215, 40), "metal": (255, 140, 15), "panes": (50, 115, 255), "dome": (255, 40, 255)}
    tile, label, cols = 128, 28, 12
    groups = [("inherited from G-Police (border = class, label = G-Police name)", inherited),
              ("the sequel's own, confirmed", confirmed),
              ("the sequel's own, proposed (border = proposed class)", proposed),
              ("ground textures not listed (class 0)", unlisted)]
    groups = [(t, ids) for t, ids in groups if ids]
    height = sum(18 + ((len(ids) + cols - 1) // cols) * (tile + label + 6) for _, ids in groups) + 6
    img = Image.new("RGB", (cols * (tile + 6) + 6, height), (24, 24, 24))
    draw = ImageDraw.Draw(img)
    y = 4
    for title, ids in groups:
        draw.text((6, y), f"{title}: {len(ids)}", fill=(230, 230, 230))
        y += 18
        for i, rid in enumerate(ids):
            w, h, rgba, _ = images[rid]
            im = Image.frombytes("RGBA", (w, h), bytes(rgba))
            bg = Image.new("RGBA", (w, h), (255, 0, 128, 255))
            bg.alpha_composite(im)
            scale = max(1, min(tile // w, tile // h))
            im = bg.convert("RGB").resize((w * scale, h * scale), Image.NEAREST)
            x0, y0 = 6 + (i % cols) * (tile + 6), y + (i // cols) * (tile + label + 6)
            row = listed.get(rid)
            border = colours[row["cls"]] if row else (70, 70, 70)
            draw.rectangle([x0 - 3, y0 - 3, x0 + tile + 2, y0 + tile + 2], outline=border, width=3)
            img.paste(im, (x0, y0))
            where = "near" if rid in near else "far only"
            draw.text((x0, y0 + tile + 3), f"TEX {rid} {w}x{h} {where}", fill=(220, 220, 220))
            if row and row["first_game"]:
                draw.text((x0, y0 + tile + 15), row["first_game"], fill=(160, 220, 160))
        y += ((len(ids) + cols - 1) // cols) * (tile + label + 6)
    out.mkdir(parents=True, exist_ok=True)
    path = out / "surface-catalog-sheet.png"
    img.save(path)
    def line(rid):
        r = listed.get(rid)
        where = f"near pavement in {len(near[rid])} worlds" if rid in near else "far pavement only"
        return f"  TEX {rid} {images[rid][0]}x{images[rid][1]} {where}" + (
            f" {r['cls']} {r['review']}" + (f" first-game:{r['first_game']}" if r["first_game"] else "") if r else "") + "\n"
    (out / "surface-catalog-sheet.txt").write_text("".join(f"{title}:\n" + "".join(line(t) for t in ids) for title, ids in groups))
    print(f"sheet: {path} ({len(inherited)} inherited, {len(proposed)} proposed, {len(confirmed)} confirmed own, {len(unlisted)} ground unlisted)")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--cue", type=Path, help="the PAL disc's cue sheet (default: the launcher's PAL library)")
    ap.add_argument("--first-game", type=Path, default=FIRST_GAME, help="G-Police's folder, read as data (default ../gp1)")
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--sheet", nargs="?", const=ROOT / ".local/surface-catalog-sheet", type=Path)
    a = ap.parse_args()
    list_digest = sha(LIST.read_bytes())
    rows = read_list(LIST)
    from pal_disc import DEFAULT_CUE
    cue = a.cue or DEFAULT_CUE
    if a.check and not Path(cue).exists():
        ok = OUTPUT.exists() and structure_ok(OUTPUT.read_text(), list_digest)
        print("surface catalogue: no disc at", cue, "- list digest and table order", "match; SKIP" if ok else "DIFFER")
        return 77 if ok else 1
    from disc_assets import MissionDisc
    disc = MissionDisc(cue)
    images, near, far = scan(disc, rows)
    first, missing = first_game_data(a.first_game.resolve())
    matched = cross_check(rows, images, first) if first else None
    cross = (f"first-game cross-check: {matched} rows agree with G-Police" if first else
             f"first-game cross-check skipped: {missing}")
    records = build(rows, images)
    if a.sheet:
        out = a.sheet.resolve()
        if not out.is_relative_to(ROOT / ".local"):
            raise SystemExit("The contact sheet is disc-derived: write it under gp2/.local")
        sheet(rows, records, images, near, far, out)
        print(cross)
        return 0
    text = catalogue_text(list_digest, records)
    if a.check:
        old = OUTPUT.read_text() if OUTPUT.exists() else ""
        same = old == text and structure_ok(old, list_digest)
        print("surface catalogue", "matches" if same else "DIFFERS", f"({len(records)} textures); {cross}")
        return 0 if same else 1
    ground = set(near) | set(far)
    counts = {c: sum(r["cls"] == c for r in records) for c in CLASSES if any(r["cls"] == c for r in records)}
    with open(cue, "rb") as f:
        cue_sha = sha(f.read())
    evidence = {
        "generator": "native/mission/surface_catalog.py", "date": "2026-12-22", "list": "native/mission/surface_classes.txt",
        "list_sha256": list_digest, "inc_sha256": sha(text.encode()),
        "identity": "TEX number, size and FNV-64 of the decoded RGBA image with RGB bytes 0..4 read as 0 (bloom's key)",
        "disc": {"cue_sha256": cue_sha, "res_rdt_sha256": sha(bytes(disc.archive))},
        "worlds_read": len(worlds(disc)), "textures": len(records), "textures_by_class": counts,
        "inherited_from_first_game": sum(1 for r in records if r["first_game"]),
        "proposed": sum(1 for r in records if r["review"].startswith("proposed-")),
        "first_game_cross_check": cross,
        "near_pavement_materials": len(near), "far_pavement_materials": len(far),
        "ground_not_listed": sorted(t for t in ground if t not in {r["id"] for r in rows}),
        "records": [dict(r, pavement="near" if r["id"] in near else "far" if r["id"] in far else "none",
                         worlds=len(near.get(r["id"], far.get(r["id"], ())))) for r in records],
    }
    OUTPUT.write_text(text)
    EVIDENCE.write_text(json.dumps(evidence, indent=1) + "\n")
    print(f"{len(records)} textures {counts}; {evidence['inherited_from_first_game']} inherited, "
          f"{evidence['proposed']} proposed; {len(evidence['ground_not_listed'])} ground textures not listed; {cross}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
