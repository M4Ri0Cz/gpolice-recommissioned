#!/usr/bin/env python3
"""Check S1's private cues against the 48 pinned S0 sources, offline.

No gameplay or acceptance assertion. Never write text, decoded audio or model
paths to the tree. See gp2/docs/SUBTITLE-S1.md for interpretation.
"""
from __future__ import annotations

import argparse
import base64
from collections import Counter, defaultdict
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys
import mmap
import struct

import numpy as np


def require(condition, message):
    if not condition:
        raise ValueError(message)


def mono(case):
    data = base64.b64decode(case["flac"], validate=True)
    raw = subprocess.check_output(["ffmpeg", "-loglevel", "error", "-i", "-",
                                   "-f", "s16le", "-"], input=data, timeout=15)
    require(len(raw) == 2 * case["samples"] and
            sha256(raw).hexdigest() == case["pcm_sha256"], "S0 audio changed")
    return np.frombuffer(raw, dtype="<i2")


def first_energy(x):
    """Independent of model times and cue files. Isolated voice takes only.

    Use an 8 ms Hanning window, 4 ms hop and the speech band. Require at
    least four hot windows out of five to ignore leading ticks. No attempt
    at voice detection inside music or effects.
    """
    windows = np.lib.stride_tricks.sliding_window_view(x, 128)[::64]
    spectrum = np.fft.rfft(windows * np.hanning(128), axis=1)
    power = np.sum(abs(spectrum[:, 2:33]) ** 2, axis=1)
    active = power > power.max() * 10 ** -3.2
    runs = np.flatnonzero(np.convolve(active, np.ones(5), mode="valid") >= 4)
    require(runs.size, "no detectable voice onset")
    return int(runs[0] + np.argmax(active[runs[0]:runs[0]+5])) * 4


def recordings(case, usage, clips, pcm):
    """Preserve S0 source origin, including leading XA padding and film cut."""
    start = 0
    for part in case["parts"]:
        clip = clips[part]
        rate = clip["rate"]
        if case["kind"] == "film":
            key = Path(clip["file"]).stem
        elif case["game"] == "gp1":
            key = str(clip["resource"])
        elif case["kind"] == "narration":
            key = ("brief-" if usage["id"].endswith(":briefing") else "debrief-")
            key += str(usage["number"])
        else:
            key = "-".join(map(str, usage["bank_channel"]))
        origin = case.get("start_frame", 0)
        stop = case.get("end_frame", clip["frames"])
        end = start + round(16000*(stop-origin)/rate)
        yield key, origin*1000//rate, stop*1000//rate, pcm[start:end]
        start = end
    require(abs(start - len(pcm)) < 2, "sample length mismatch")


def check_track(track):
    rows = defaultdict(list)
    for line in track.read_text(encoding="ascii").splitlines():
        key, begin, end, speaker, words = line.split("\t")
        begin, end = int(begin), int(end)
        require(speaker and words and len(words) <= 76 and words.count("|") <= 1,
                f"invalid phrase {key}")
        require(begin >= 0 and begin < end and
                (not rows[key] or rows[key][-1][1] <= begin), f"bad interval {key}")
        rows[key].append((begin, end))
    return dict(rows)


# Following calls on the gameplay routes. Separate from the fixed S0 sample.
FOLLOW = {"gp1": {"891": "M1.13", "895": "M1.12", "889": "M1.10"},
          "gp2": {"19-1": "pal:story:1:14", "64-13": "pal:story:1:16"}}


def read_index(s0):
    sources = [json.loads((s0 / f"{f}.json").read_text())
               for f in ("pc", "pal", "films")]
    cases = [c for source in sources for c in source["cases"]]
    uses = {u["id"]: u for source in sources for u in source["uses"]}
    clips = {k: v for source in sources for k, v in source["clips"].items()}
    return cases, uses, clips


def extension(root, clip, start=0, end=None):
    """Decode an identified take or short overlap in memory, verifying S0 hashes."""
    rate = clip["rate"]
    first = int(start * rate)
    last = clip["frames"] if end is None else int(end * rate)
    require(0 <= first < last <= clip["frames"], "invalid source interval")
    if "resource" in clip:
        with (root / "gp1/local/oem-disc" / clip["container"]).open("rb") as stream:
            stream.seek(clip["record_offset"]+20)
            payload = stream.read(clip["frames"]+20)
        require(sha256(payload).hexdigest() == clip["sha256"], "wrong PC speech resource")
        curve = (root / "gp1/src/audio_levels.inc").read_bytes().split(b"*/", 1)[1]
        levels = np.array([int(s) for s in curve.split(b",") if s.strip()], dtype="<i2")
        raw = levels[np.frombuffer(payload[20+first:20+last], dtype="u1")].tobytes()
        channels = 1
    else:
        # Original SCES-01625 channel sectors. Reuse the native asset reader.
        sys.path[:0] = [str(root / "gp2/native/mission"), str(root / "gp2")]
        try:
            from presentation_assets import read_xa
        finally:
            del sys.path[:2]
        base = clip["lba"]
        channels = clip["channels"]
        with (root / "media/Weapons of Justice.bin").open("rb") as stream:
            with mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as disc:
                digest, n = sha256(), 0
                for sector in range(base, len(disc) // 2352):
                    p = sector * 2352
                    if disc[p+17] == clip["channel"] and disc[p+18] & 4:
                        n += 1
                        digest.update(disc[p+24:p+24+18*128])
                        if n == clip["sectors"]:
                            break
                require(digest.hexdigest() == clip["sha256"], "wrong PAL channel")
                pcm = read_xa(disc, (base, (sector-base+1)*2048), clip["channel"])
        require(struct.unpack_from("<IHHI", pcm) == (rate, channels, 16, clip["frames"]),
                "invalid XA audio")
        raw = pcm[12+first*2*channels:12+last*2*channels]
    buf = subprocess.check_output(["ffmpeg", "-v", "error", "-f", "s16le",
                                   "-ar", str(rate), "-ac", str(channels), "-i", "-",
                                   "-ar", "16000", "-ac", "1", "-f", "s16le", "-"],
                                  input=raw, timeout=30)
    return np.frombuffer(buf, dtype="<i2")


def analyse(s0, s1, root):
    cases, uses, clips = read_index(s0)
    times = {}
    for game in ("gp1", "gp2"):
        selected = [c for c in cases if c["game"] == game]
        require(Counter(c["kind"] for c in selected) ==
                Counter(radio=12, difficult=4, narration=4, film=2, control=2),
                "unexpected sample composition")
        expected, energy = set(), {}
        voices = check_track(s1 / f"{game}.tsv")
        for c in selected:
            samples = mono(c)
            if c["kind"] == "control":
                continue
            require(np.any(samples), "silent source with a cue")
            usage = uses[c["uses"][0]]
            for uid in c["uses"]:
                require(uses[uid]["parts"] == c["parts"], "mismatched take")
            for key, start, end, x in recordings(c, usage, clips, samples):
                if key == "brief-29":
                    # A two-word truncation inside an order. Verify the overlap,
                    # then permit its complete spoken sentence in S1 only.
                    overlap = extension(root, clips[c["parts"][0]], 8, 16)
                    require(np.array_equal(x[8*16000+128:-128], overlap[128:4*16000-128]),
                            "briefing overlap mismatch")
                    end = 16000
                if key == "OUTA":
                    # Both sector calls straddle the S0 cut. Match its interior
                    # sample for sample, excluding the resampler's edge taps.
                    require((start, end) == (38000, 53000), "unexpected OUTA cut")
                    full = extension(root, clips[c["parts"][0]], 35, 56)
                    offset = (start - 35000) * 16
                    require(len(full) == 21 * 16000 and
                            np.array_equal(x[160:-160],
                                           full[offset+160:offset+len(x)-160]),
                            "OUTA overlap mismatch")
                    start, end = 35000, 56000
                expected.add(key)
                require(key in voices and voices[key][0][0] >= start and
                        voices[key][-1][1] <= end, f"missing or out of bounds {key}: {start}-{end}")
                if c["kind"] == "film":
                    continue
                onset = first_energy(x)
                require(energy.setdefault(key, onset) == onset, "inconsistent reuse")
        for key, uid in FOLLOW[game].items():
            u = uses[uid]
            clip = clips[u["parts"][-1]]
            recorded = str(clip["resource"]) if game == "gp1" else "-".join(map(str, u["bank_channel"]))
            require(recorded == key, "supplementary recording changed")
            expected.add(key)
            x = extension(root, clip)
            require(key in voices and voices[key][-1][1] <= clip["frames"]*1000//clip["rate"],
                    f"bad supplementary interval {key}")
            energy[key] = first_energy(x)
        require(expected == set(voices), "unexpected keys in track")
        delta = [abs(voices[k][0][0] - t) for k, t in energy.items()]
        print(f"{game}: {len(voices)} takes, {sum(map(len, voices.values()))} cues, "
              f"{len(delta)} isolated energy checks, max cue vs energy {max(delta)} ms",
              file=sys.stderr)
        times[game] = energy
    return times


def main():
    local = Path(__file__).resolve().parents[1] / ".local"
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--s0", type=Path, default=local / "subtitle-s0")
    parser.add_argument("--s1", type=Path, default=local / "subtitle-s1")
    parser.add_argument("--media", type=Path,
                        default=Path.home() / ".local/share/gpolice-recommissioned/current",
                        help="installation with PC OEM folder, English PAL BIN and native readers")
    args = parser.parse_args()
    print(json.dumps(analyse(args.s0, args.s1, args.media), sort_keys=True, indent=2))


if __name__ == "__main__":
    main()
