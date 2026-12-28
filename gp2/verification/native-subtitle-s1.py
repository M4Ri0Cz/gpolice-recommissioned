"""Exercise the 20 PAL S0 standalone takes in both editions without changing a cache."""
import argparse
import hashlib
import json
import mmap
import math
import statistics
import os
from pathlib import Path
import shutil
import resource
import struct
import subprocess
import sys
import tempfile


def main():
    p = argparse.ArgumentParser()
    p.add_argument("probe", type=Path)
    p.add_argument("mission", type=Path, help="Imported Story 1 mission directory")
    p.add_argument("pal", type=Path, help="Private S0 pal.json")
    p.add_argument("bin", type=Path, help="Original English SCES-01625 BIN")
    p.add_argument("track", type=Path, help="Private S1 GP2 track")
    p.add_argument("scratch", type=Path, help="Private .local workspace")
    p.add_argument("--report", type=Path, help="Optional new metadata-only JSON report")
    p.add_argument("--game", type=Path, default=Path(__file__).resolve().parents[1])
    a = p.parse_args()
    sys.path[:0] = [str(a.game / "native/mission"), str(a.game)]
    from pal_disc import form1_data
    from presentation_assets import read_xa, iso_files
    from remaster_assets import AudioPack, PCM, write_pair
    pack = AudioPack()
    study = json.loads(a.pal.read_text())
    uses = {item["id"]: item for item in study["uses"]}
    a.scratch.mkdir(parents=True, exist_ok=True)
    if ".local" not in a.scratch.resolve().parts:
        raise ValueError("Use a private .local directory")
    with tempfile.TemporaryDirectory(dir=a.scratch) as folder:
        root = Path(folder).resolve()
        home = root / "home"
        home.mkdir()
        ini = home / "GPoliceWOJ.ini"
        shutil.copyfile(a.game / "config/GPoliceWOJ.ini", ini)
        env = dict(os.environ, SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="offscreen",
                   LIBGL_ALWAYS_SOFTWARE="1", HOME=str(home), XDG_CONFIG_HOME=str(home),
                   XDG_DATA_HOME=str(home), XDG_CACHE_HOME=str(home), WOJ_CONFIG=str(ini),
                   GP_SUBTITLE_S1=str(a.track.resolve()), GP_SUBTITLE_TRACE="1")
        env["XDG_RUNTIME_DIR"] = str(home)
        home.chmod(0o700)
        env["LP_NUM_THREADS"] = "3"
        env["SDL_JOYSTICK_HIDAPI"] = "0"
        env.pop("DISPLAY", None)
        env.pop("WAYLAND_DISPLAY", None)
        env.pop("SDL_AUDIO_DEVICE_NAME", None)
        with a.bin.open("rb") as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as track:
            if hashlib.sha256(track).hexdigest() != study["sources"]["bin_sha256"]:
                raise ValueError("Unexpected PAL source")
            volume = form1_data(stream, 16, 2048)
            index = form1_data(stream, struct.unpack_from("<I", volume, 158)[0],
                               struct.unpack_from("<I", volume, 166)[0])
            files = dict(iso_files(stream, index))
            count = 0
            for item in study["cases"]:
                if item["kind"] in ("control", "film"):
                    continue
                source, = item["parts"]
                clip = study["clips"][source]
                original = read_xa(track, files[clip["file"]], clip["channel"])
                if hashlib.sha256(original[PCM.size:]).hexdigest() != clip["decoded_sha256"]:
                    raise ValueError("Unexpected PAL decoded take")
                remastered = pack.speech(clip["file"], clip["channel"], original)
                if PCM.unpack_from(remastered)[0] != 44100:
                    raise ValueError("Missing remastered speech")
                folder = root / str(count)
                folder.mkdir()
                audio = a.mission.resolve() / "audio"
                (folder / "music").symlink_to(audio / "music", target_is_directory=True)
                for edition in ("", "original"):
                    (folder / edition).mkdir(exist_ok=True)
                    (folder / edition / "engine.pcm").symlink_to(audio / edition / "engine.pcm")
                done = set()
                with (folder / "uses").open("w") as manifest:
                    for use_id in item["uses"]:
                        use = uses[use_id]
                        if use["parts"] != [source]:
                            raise ValueError("Reused take changed identity")
                        if use["kind"] == "radio":
                            bank, channel = use["bank_channel"]
                            key = "radio-" + str(use["index"])
                            print(use_id, key, 0, use["index"], bank, channel, file=manifest)
                        else:
                            key = use["kind"]
                            print(use_id, key, use["number"], -1, -1, -1, file=manifest)
                        if key not in done:
                            write_pair(folder / (key + ".pcm"), original, remastered)
                            done.add(key)
                count += 1
        if count != 20:
            raise ValueError("Unexpected S0 selection")
        free = shutil.disk_usage(root).free
        print("free", free, flush=True)
        if free < 25_000_000_000:
            raise ValueError("Insufficient free space")
        resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
        resource.setrlimit(resource.RLIMIT_FSIZE, (16_000_000, 16_000_000))
        track_hash = hashlib.sha256(a.track.read_bytes()).hexdigest()
        result = subprocess.run([str(a.probe.resolve()), str(root), str(a.mission.resolve())],
                                env=env, timeout=115, stdout=subprocess.PIPE, text=True)
        print(result.stdout, end="")
        result.check_returncode()
        if track_hash != hashlib.sha256(a.track.read_bytes()).hexdigest():
            raise ValueError("Track changed during measurement")
        rows, deltas = [], []
        for line in result.stdout.splitlines():
            x = line.split()
            if x[0] == "onset":
                _, use, key, hd, hz, pcm, frame, error, cursor = x
                rows.append(dict(use=use, key=key, edition="remastered" if int(hd) else "original",
                                 draw_hz=int(hz), pcm_ms=float(pcm), display_ms=float(frame),
                                 error_ms=round(float(error), 2), cursor_ms=int(cursor)))
            elif x[0] == "max_cursor_delta":
                deltas.append(float(x[-1]))
        if len(rows) != 66 or len(deltas) != 66 or len({r["key"] for r in rows}) != 20:
            raise ValueError("Incomplete PAL measurement")

        def stats(part):
            errors = sorted(abs(row["error_ms"]) for row in part)
            return dict(count=len(errors), median_ms=round(statistics.median(errors), 2),
                        p95_ms=errors[math.ceil(.95*len(errors))-1], worst_ms=max(errors),
                        minimum_signed_ms=min(row["error_ms"] for row in part))

        report = dict(pilot="PAL S1", disc="English SCES-01625", track_sha256=track_hash,
                      probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(),
                      measurement="First 10 ms RMS bin over 32 signed 16-bit steps in queued PCM. First visible overlay on a black 640x360 GL surface. Submitted minus queued frames at draw start. Absolute errors with nearest-rank p95.",
                      limits="Automated SDL dummy output. Forced standalone starts. No physical device latency, scanout or human verification.",
                      summary=stats(rows), recordings=20, uses=len({r["use"] for r in rows}),
                      by_edition={e: stats([r for r in rows if r["edition"] == e])
                                  for e in ("original", "remastered")},
                      by_hz={hz: stats([r for r in rows if r["draw_hz"] == hz])
                             for hz in (10, 50)}, max_cursor_delta_ms=max(deltas),
                      checks=[line for line in result.stdout.splitlines() if line.endswith("passed")],
                      starts=rows)
        print(json.dumps(report["summary"]))
        if a.report:
            with a.report.open("x") as f:
                json.dump(report, f, indent=2)
                f.write("\n")


if __name__ == "__main__":
    main()
