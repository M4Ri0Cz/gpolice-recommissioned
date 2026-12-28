"""Check a private English Weapons of Justice S3 delivery against its source inventory."""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / "shared"))
from subtitle_pack import compile_pack, unique_fields


def read(path):
    return json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=unique_fields)


def check(condition, reason):
    if not condition:
        raise ValueError(reason)


def verify(inventory, pilot, directory):
    radio = read(directory / "radio/recordings.json")
    narration = read(directory / "narration/recordings.json")
    pack = read(directory / "pack/gp2.en.json")
    binary = (directory / "pack/gp2.en.gps").read_bytes()
    check(pack["source"] == inventory["sources"]["disc"] == "SCES-01625", "wrong PAL source")
    check(pack["game"] == pilot["game"] == "gp2" and pack["locale"] == "en", "wrong game or language")
    check(compile_pack(pack) == binary, "compiled pack differs from the reviewed source")

    reviewed = {r["key"]: r for r in radio + narration}
    check(len(radio) == 683 and len(narration) == 60 and len(reviewed) == 743, "incomplete review")
    mapping, uses = {}, {}
    silent = set()
    for use in inventory["uses"]:
        if use.get("category") not in ("story", "bonus"):
            continue
        uid = use["id"]
        if not use["parts"]:
            check(use["kind"] == "radio" and use["bank_channel"][1] < 0, f"unresolved voice {uid}")
            silent.add(uid)
            continue
        source, = use["parts"]
        if use["kind"] == "radio":
            key = "-".join(map(str, use["bank_channel"]))
        else:
            prefix = {"briefing": "brief", "debrief": "debrief"}[use["kind"]]
            key = f'{prefix}-{use["number"]}'
        check(mapping.setdefault(key, source) == source, f"ambiguous source for {key}")
        clip = inventory["clips"][source]
        check(all(reviewed[key][k] == clip[k] for k in ("kind", "sha256", "frames", "rate")),
              f"recording identity or duration changed for {key}")
        if use["kind"] != "briefing":
            uses[uid] = dict(id=uid, parts=[key], sites=use.get("sites", []),
                             script_sha256=use.get("script_sha256"))
    check(len(silent) == 29 and len(uses) == 854, "wrong number of voiced uses or text-only messages")
    check(set(reviewed) == set(mapping) and len(set(mapping.values())) == 743, "missing source")
    expected = {k: r for k, r in reviewed.items() if not k.startswith("brief-")}
    for r in pilot["recordings"]:
        if r["kind"] == "radio":
            check(expected[r["key"]] == r, "S2 radio decision changed")
        elif r["kind"] == "film":
            expected[r["key"]] = r
    for use in pilot["uses"]:
        if use["parts"] in (["INTA"], ["OUTA"]):
            uses[use["id"]] = use
    check(len(expected) == 715 and expected == {r["key"]: r for r in pack["recordings"]},
          "unexpected playable set or changed cues")
    check(uses == {u["id"]: u for u in pack["uses"]}, "usage, script digest or event sites differ")
    return dict(sha256=sha256(binary).hexdigest(), recordings=len(expected), uses=len(uses),
                text_only=len(silent), cues=Counter(r["kind"] for r in expected.values() for _ in r["cues"]))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--inventory", type=Path, default=ROOT / ".local/subtitle-s0/pal.json")
    parser.add_argument("--pilot", type=Path, default=ROOT / ".local/subtitle-s2/gp2.en.json")
    parser.add_argument("--directory", type=Path, default=ROOT / ".local/subtitle-s3")
    args = parser.parse_args()
    try:
        print(json.dumps(verify(read(args.inventory), read(args.pilot), args.directory), sort_keys=True))
    except (ValueError, KeyError, TypeError, OSError) as error:
        parser.error(str(error))
