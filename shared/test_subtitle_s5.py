#!/usr/bin/env python3
"""Check private movie additions against S3/S4, the two decoders and the issued packs."""
import argparse
import hashlib
import json
from pathlib import Path

from subtitle_pack import compile_pack, unique_fields


def require(ok, why):
    if not ok:
        raise ValueError(why)


def read(path):
    return json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=unique_fields)


def master(folder, game):
    doc = read(folder / (game + ".en.json"))
    pack = (folder / (game + ".en.gps")).read_bytes()
    require(doc["game"] == game and compile_pack(doc) == pack, f"{game} binary differs from master")
    return doc, hashlib.sha256(pack).hexdigest()


def separate(doc):
    films = {r["key"]: r for r in doc["recordings"] if r["kind"] == "film"}
    standalone = [r for r in doc["recordings"] if r["key"] not in films]
    uses = [u for u in doc["uses"] if films.keys().isdisjoint(u["parts"])]
    return films, dict(doc, recordings=standalone, uses=uses)


def check(root, game):
    old, _ = master(root / "old", game)
    new, digest = master(root / "pack", game)
    pilot, before = separate(old)
    films, after = separate(new)
    require(before == after, "Unexpected change outside films")
    require(not any(r["key"].startswith("brief-") for r in after["recordings"]), "Briefing track")
    if game == "gp1":
        expected = {"INTA", "INTH", "HORTA", "OUTA"}
        expected.update(f"CAM{i}A" for i in range(1, 8))
        expected.update(f"STR{i}A" for i in range(1, 7))
        index = read(root / "pc" / "inventory.json")["clips"]
        cuts = {Path(x["file"]).stem: x for x in index.values()}
        require(len(index) == 17 and cuts.keys() == expected, "Unexpected PC inventory")
    else:
        expected = {"INTA", "OUTA"} | {f"GPCUT{i}" for i in range(1, 9)}
        cuts = read(root / "pal" / "cuts.json")
        require(cuts.keys() == expected | {"PSYGLOGO", "DOLBYS", "LOGO"}, "Unexpected PAL inventory")
        require(cuts["LOGO"]["frames"] == 0, "Silent logo changed")
        for key, frames in (("INTA", 5641), ("OUTA", 7039)):
            require(cuts[key]["end"] == frames * 1512, f"{key} caller boundary")
    require(films.keys() == expected, f"{game} missing or extra film")
    for key, item in films.items():
        cut = cuts[key]
        require(item["sha256"] == cut["sha256"] and item["rate"] == cut["rate"]
                and item["frames"] == cut.get("end", cut["frames"]), f"Wrong soundtrack for {key}")
        uid = f"pc-film-{key}-mix" if game == "gp1" else cut["id"]
        uses = [u for u in new["uses"] if key in u["parts"]]
        require(len(uses) == 1 and uses[0]["parts"] == [key] and uses[0]["id"] == uid, uid)
        if key in pilot:
            require(pilot[key]["sha256"] == item["sha256"], f"Replaced pilot source {key}")
    count = sum(len(r["cues"]) for r in films.values())
    print(f"{game}  {len(films)} cuts  {count} cues  {digest}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--private", type=Path, required=True, help="Path to the private S5 archive")
    args = parser.parse_args()
    for title in ("gp1", "gp2"):
        check(args.private, title)
