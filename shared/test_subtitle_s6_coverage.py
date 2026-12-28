#!/usr/bin/env python3
"""Reconcile the two private S5 packs with their S0 inventories and S3–5 observations.

Run with --private gp2/.local and optionally --output gp2/.local/subtitle-s6.
Only the aggregate is suitable for evidence outside the private archive.
"""
import argparse
import hashlib
import json
import re
from collections import Counter, defaultdict
from pathlib import Path

from subtitle_pack import require, tick
from test_subtitle_s5 import master, read, separate


def fingerprint(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


# Keep inference and uncertainty separate from transcript accuracy. These are
# selected persistent caveats in the S3/S4 radio and S5 film decision records.
CAVEATS = {
    "gp1": {
        "821": "masked consonant", "883": "linking syllable", "1037": "linking words",
        "733": "contextual speaker", "INTA": "names and abbreviations",
        "HORTA": "name and rebuke", "STR2A": "phonetic name",
        "STR3A": "radio fault and loss", "STR5A": "contextual identification",
    },
    "gp2": {
        "30-1": "shout count", "89-2": "phonetic cry", "7-1": "credits word",
        "INTA": "surname and two contextual readings", "GPCUT5": "description",
        "OUTA": "overlap, contact count and masked syllables",
    },
}


def observe(pc, stage, pack_hash, uses, takes, s5):
    """Join prior observations only by recording and unchanged cue boundaries."""
    seen = defaultdict(set)
    verified = defaultdict(set)
    work = stage / "playback"
    if pc:
        mix = read(work / "summary.json")
        require(mix["pack"] == pack_hash, "S4 mix pack")
        trials = read(work / "verified.json")["retained_setup_trials"]
        for name, run in mix["runs"].items():
            if name not in trials:
                require(run["pack_sha256"] == pack_hash, "S4 route pack")
                for key in run["displayed"]:
                    seen[str(key)].add("mixer/" + name)
        for row in mix["timing"]:
            if row["valid"] and row["correlation"] > .55 and row["run"] not in trials:
                verified[row["key"]].add(row["cue_ms"])
    else:
        mix = read(work / "timing.json")
        require(mix["track_sha256"] == pack_hash, "S3 mix pack")
        for row in mix["starts"]:
            key = row["key"]
            require(uses[row["use"]]["parts"] == [key], "S3 timing use")
            seen[key].add("mixer/" + row["use"])
            verified[key].add(min(takes[key]))

    for path in (stage / "runs").glob("*/" + ("plan.json" if pc else "route.json")):
        plan = read(path)
        if "installed" not in plan["flags"] or (pc and plan["pack"] != pack_hash):
            continue
        with (path.parent / "log").open(errors="replace") as trace:
            for line in trace:
                frame = re.search(r"\[s1-frame\] \d+ \d+ (\S+) (\d+) (\d+)", line)
                if frame:
                    key, pos, cue = frame.groups()
                    require(int(cue) in takes[key] and int(pos) >= int(cue), "Unexpected visible cue")
                    seen[key].add("installed/" + path.parent.name)

    counts = {}
    for key, starts in takes.items():
        if not key[0].isupper():
            continue
        if pc:
            name = {"INTA": "Native", "INTH": "IntroH", "HORTA": "OpenHORTAB"}.get(key, "Open" + key)
            folder = s5 / "runs" / name
            rows = read(folder / "mix.json")
            matches = {x["cue"] for x in rows if x["r"] > .55 and x["key"] == key}
        else:
            name = {"INTA": "intro", "OUTA": "ending"}.get(key, "live" + key[-1])
            folder = s5 / "palruntime/runs" / name
            info = read(folder / "mix.json")
            require(info["key"] == key and info["regressions"] == 0, "PAL cut")
            matches = {x["start"] for x in info["rows"] if x.get("correlation", 0) > .55}
        require(read(folder / "plan.json")["key"] == key and matches & starts, "Movie measurement")
        seen[key].add("film/" + name)
        verified[key].update(matches & starts)
        counts[key] = len(verified[key])
    require(sum(counts.values()) == (67 if pc else 203), "Changed S5 matches")
    require(verified.keys() <= seen.keys() <= takes.keys(), "Observation identity")
    for key, markers in verified.items():
        require(markers <= takes[key], "Changed timing marker")
    return seen, verified


def audit(base, game):
    pc = game == "gp1"
    stage = base / ("subtitle-s4" if pc else "subtitle-s3")
    s5 = base / "subtitle-s5"
    previous, prior_hash = master(stage / "pack", game)
    current, digest = master(s5 / "pack", game)
    require(previous == master(s5 / "old", game)[0], "S5 baseline differs")
    require(separate(previous)[1] == separate(current)[1], "Non-film edit")
    frozen = next(r for r in read(s5 / "checks/public.json")["packs"] if r["game"] == game)
    require(digest == frozen["sha256"] and prior_hash == frozen["base_sha256"], "Pack digest")

    source = base / "subtitle-s0" / ("pc.json" if pc else "pal.json")
    inv = read(source)
    inventory = inv["clips"]
    uses = {u["id"]: u for u in current["uses"]}
    records = {r["key"]: r for r in current["recordings"]}
    narration = read(stage / "narration/review.json")
    lines = read(stage / "radio/summary.json")
    # GPSB alone cannot prove the use metadata or cue IDs. Independently join
    # each take to the reviewed track, including prior accepted film decisions.
    for kind, folder in (("radio", stage / "radio"), ("narration", stage / "narration"),
                         ("film", s5 / ("pc" if pc else "pal"))):
        approved = {r["key"]: r for r in read(folder / "recordings.json")
                    if not r["key"].startswith("brief-")}
        require(approved == {k: r for k, r in records.items() if r["kind"] == kind}, "Reviewed " + kind)
    retained = 0
    for key, old in separate(previous)[0].items():
        if pc or key == "OUTA":
            for cue in old["cues"]:
                require(cue in records[key]["cues"], "Prior film decision")
                retained += 1
    require(retained == (8 if pc else 9), "Prior film selection")

    caveats = CAVEATS[game].copy()
    radio, direct, expected, linked = set(), set(), set(), set()
    messages, exclusions, bindings = [], [], {}
    for uid, note in narration.items():
        require(note["status"].startswith("AI reviewed"), "Unreviewed narration")
        if "caveat" in note["status"]:
            caveats[uid] = "narration wording"

    def bind(key, role, clip_id, item):
        ref = (role, clip_id, item["sha256"], item["rate"], item.get("end", item["frames"]))
        require(bindings.setdefault(key, ref) == ref, "Conflicting recording identity")
        if role in ("briefing", "debrief"):
            require(narration[key]["sha256"] == item["sha256"], "Reviewed narration identity")
        if role == "briefing":
            require(key not in records, "Duplicate briefing overlay")
            return
        take = records[key]
        require(take["kind"] == ("narration" if role == "debrief" else role), "Wrong role")
        require(ref[2:] == (take["sha256"], take["rate"], take["frames"]), "Recording identity")
        require(all(cue["speaker"].strip() and cue["text"].strip() for cue in take["cues"]), "Empty cue")

    def reference(u, parts):
        uid = u["id"]
        require(uid not in expected and uses[uid] == dict(id=uid, parts=parts,
                script_sha256=u.get("script_sha256"), sites=u.get("sites", [])), "Use mismatch " + uid)
        expected.add(uid)

    if pc:
        for clip, item in inventory.items():
            if item["kind"] == "speech" and item["bank"] == "RadSpch":
                key = str(item["resource"])
                radio.add(key)
                bind(key, "radio", clip, item)
    for u in inv["uses"]:
        uid, parts, kind = u["id"], u["parts"], u["kind"]
        if kind == "radio":
            if u.get("category") == "movie":
                require(not u["sites"], "Movie table has a direct event")
                exclusions.append(dict(id=uid, reason="movie table", resources=parts))
                continue
            if not parts:
                reason = "unresolved pair" if pc and u["bank_channel"][0] >= 0 else "text only"
                exclusions.append(dict(id=uid, reason=reason, sites=u["sites"], selector=u["bank_channel"]))
                continue
            if pc:
                keys = [str(inventory[p]["resource"]) for p in parts]
                require(u["lookup"][-1]["parts"] == parts, "PC lookup")
            else:
                keys = ["-".join(map(str, u["bank_channel"]))]
                require(len(parts) == 1 and uid in inventory[parts[0]]["campaign_uses"], "PAL use")
                radio.add(keys[0])
                bind(keys[0], "radio", parts[0], inventory[parts[0]])
            reference(u, keys)
            linked.update(keys)
            if u["sites"]:
                direct.update(keys)
            messages.append(uses[uid])
        elif kind in ("narration", "briefing", "debrief"):
            brief = u["section"] == 1 if pc else kind == "briefing"
            keys = []
            for part in parts + u.get("alternate_parts", []):
                item = inventory[part]
                key = str(item["resource"]) if pc else ("brief-" if brief else "debrief-") + str(u["number"])
                bind(key, "briefing" if brief else "debrief", part, item)
                keys.append(key)
            if brief:
                exclusions.append(dict(id=uid, reason="printed briefing", recordings=keys))
            else:
                reference(u, keys)
    for key in radio - linked:
        reference({"id": "RadSpch.asset." + key}, [key])

    if pc:
        films = read(base / "subtitle-s0/films.json")
        for uid in ("M12.3", "M12.6", "S5.0"):
            require(uses[uid]["parts"] == ["279", "1109"], "PC duplicate slot")
        require(films["clips"] == read(s5 / "pc/inventory.json")["clips"], "PC decoder inventory")
        for u in films["uses"]:
            clip, = u["parts"]
            cut = films["clips"][clip]
            key = Path(cut["file"]).stem
            bind(key, "film", clip, cut)
            reference(u, [key])
    else:
        by_id = {u["id"]: u for u in inv["uses"]}
        for key, item in read(s5 / "pal/cuts.json").items():
            u = by_id[item["id"]]
            clip, = u["parts"]
            require(all(inventory[clip][k] == item[k] for k in ("rate", "sha256", "frames")), "PAL import")
            if key in ("PSYGLOGO", "DOLBYS", "LOGO"):
                exclusions.append(dict(id=u["id"], reason="no speech", resources=[clip]))
            else:
                require(item["end"] == u.get("presentation_frames", item["frames"]), "PAL presentation")
                bind(key, "film", clip, item)
                reference(u, [key])

    require(expected == uses.keys(), "Unexpected reference")
    require(narration.keys() == {k for k, v in bindings.items() if v[0] in ("briefing", "debrief")},
            "Narration inventory")
    require(len(radio) == lines["coded_sha256_verified"] == lines["clean_and_filtered_passes"] // 2,
            "Radio verification")
    require(caveats.keys() <= bindings.keys(), "Unrecognised caveat")
    resources = {v[1] for v in bindings.values()}
    ignored = {k: item["kind"] for k, item in inventory.items() if k not in resources}
    if not pc:
        orphan = {p for p in ignored if ignored[p] == "radio"}
        require(orphan == set(by_id["pal:movie:8:5"]["parts"]), "Unexplained PAL movie resource")
    require(Counter(ignored.values()) == ({"effect": 1, "synthetic": 1} if pc else
            {"control": 2, "film": 3, "radio": 1}), "Unexplained inventory gap")
    starts = {k: {tick(c["start"], r["rate"]) for c in r["cues"]} for k, r in records.items()}
    seen, verified = observe(pc, stage, prior_hash, uses, starts, s5)
    require(len(seen) == (192 if pc else 76) and len(verified) == (178 if pc else 62),
            "Prior observation set incomplete")
    rows, groups = {}, defaultdict(Counter)
    for key, (role, clip, sha, rate, frames) in sorted(bindings.items()):
        marks = sorted(verified.get(key, ()))
        count = len(starts.get(key, ()))
        rows[key] = dict(role=role, source=clip, sha256=sha, rate=rate, frames=frames, cues=count,
                         seen=sorted(seen.get(key, ())), verified_positions_ms=marks, caveat=caveats.get(key))
        groups[role].update(inventoried=1, transcribed=1, ai_reviewed=1, timed=int(count > 0),
                            cues=count, direct_action=int(key in direct), observed=int(key in seen),
                            verified_audio_sample=int(bool(marks)), cited_caveats=int(key in caveats))
    report = dict(pack_sha256=digest, prior_pack_sha256=prior_hash, recordings=len(records), uses=len(uses),
                  observed_keys=len(seen), audio_matched_keys=len(verified), retained_film_cues=retained,
                  direct_text_only=sum(bool(e.get("sites")) for e in exclusions),
                  direct_radio_observed=len(direct & seen.keys()),
                  cues=sum(map(len, starts.values())), groups=dict(groups), source_index=fingerprint(source),
                  radio_uses=len(messages), direct_radio_uses=sum(bool(u["sites"]) for u in messages),
                  action_sites=sum(len(u["sites"]) for u in messages), audit_only=len(radio - linked),
                  unvoiced_or_excluded_rows=Counter(e["reason"] for e in exclusions),
                  excluded_resources=Counter(ignored.values()))
    return report, dict(bindings=rows, uses=uses, excluded=exclusions, excluded_resources=ignored)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--private", required=True, type=Path, help="Parent of subtitle-s0 through subtitle-s5")
    parser.add_argument("--output", type=Path, help="New reports under an ignored .local directory")
    args = parser.parse_args()
    report = dict(scope=(
        "S0 source census and S3 to S5 private AI review. Prior controlled and installed draws combined "
        "by key. Direct action means a script reference. Observed means at least one earlier subtitle draw. "
        "Verified means at least one matched digital audio sample. Timed counts the player track. "
        "Caveats flag selected wording and speaker uncertainties. No personal acceptance or word error "
        "rate is implied."), pc_film_index=fingerprint(args.private / "subtitle-s0/films.json"))
    detail = {}
    for game in ("gp1", "gp2"):
        report[game], detail[game] = audit(args.private, game)
    if args.output:
        require(".local" in args.output.resolve().parts, "Keep private coverage in .local")
        args.output.mkdir(parents=True, mode=0o700, exist_ok=True)
        for name, data in (("coverage-detail", detail), ("coverage", report)):
            with (args.output / (name + ".json")).open("x", encoding="utf-8") as handle:
                json.dump(data, handle, indent=2, sort_keys=True)
                handle.write("\n")
    print(json.dumps(report, indent=2, sort_keys=True))
