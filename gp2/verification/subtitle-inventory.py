"""Read-only census for the English subtitle study. Print counts, never script text.

Run from the shared source tree with the development media from CHECKPOINT.md.
No game, GPed settings, transcription models, playback or audio exports involved.
"""
from collections import Counter, defaultdict
import hashlib
import json
import mmap
from pathlib import Path
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "gp1/scripts"), str(ROOT / "gp2/native/mission")]
from audit_campaign import OriginalImage, catalog_names, container_names, decode_record, table, u32
from catalog import catalog, movie_catalog
from disc_assets import MissionDisc
from music_assets import CUTSCENE_TRACKS, radio_file
from pal_disc import DEFAULT_CUE, form1_data
from presentation_assets import briefing_source, iso_files, read_xa
from debrief_assets import debrief_source
from remaster_assets import AudioPack, PCM, INDEX


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def pointers(blob, count, offset):
    n, = struct.unpack_from("<H", blob, count)
    return struct.unpack_from(f"<{n}I", blob, u32(blob, offset))


def messages(blob, pal):
    # As in editor/stock_events.py. Count authored sites, never evaluate an event.
    records = pointers(blob, 2, 12)
    uses = defaultdict(list)
    for event, at in enumerate(pointers(blob, 4, 16)):
        for j in range(blob[at+3]):
            op = u32(blob, u32(blob, at+8) + 4*j)
            code = u32(blob, op)
            if code == 9 or (pal and code == 57):
                msg = u32(blob, op+4)
                if msg not in records:
                    raise ValueError("Unknown message pointer")
                uses[msg].append((event, j, code))
    for i, at in enumerate(records):
        speaker, start, bank, channel = struct.unpack_from("<IIhh", blob, at)
        raw = blob[start:blob.index(0, start)]
        yield i, (bank, channel), speaker, raw, uses[at]


class Summary:
    def __init__(self):
        self.counts = Counter()
        self.texts = defaultdict(set)
        self.clips = set()
        self.direct_clips = set()
        self.unmatched = Counter()

    def add(self, pair, raw, sites, clips):
        self.counts["messages"] += 1
        self.counts["nonblank"] += bool(raw.strip())
        self.counts["over_80_before_labels"] += len(raw) > 80
        self.counts["action_9_sites"] += sum(code == 9 for _, _, code in sites)
        self.counts["action_57_sites"] += sum(code == 57 for _, _, code in sites)
        self.counts["without_direct_site"] += not sites
        self.counts["multiple_direct_sites"] += len(sites) > 1
        self.counts[f"with_{len(clips)}_parts"] += 1
        if clips:
            self.texts[pair].add(raw)
            self.clips.update(clips)
            if any(code == 9 for _, _, code in sites):
                self.direct_clips.update(clips)
        else:
            self.unmatched[str(pair)] += 1

    def result(self):
        def simplify(raw):
            return "".join(c for c in raw.decode("latin1").casefold() if c.isalnum())

        return dict(self.counts, resolved_pairs=len(self.texts), distinct_clips=len(self.clips),
                    clips_at_direct_action_9=len(self.direct_clips),
                    pairs_with_multiple_raw_strings=sum(len(v) > 1 for v in self.texts.values()),
                    differing_after_casefold_alnum=sorted(pair for pair, strings in self.texts.items()
                                                         if len(set(map(simplify, strings))) > 1),
                    unmatched_pairs=dict(self.unmatched))


def pc():
    path = ROOT / "gp1/local/oem-disc"
    exe = OriginalImage((path / "GPOLICE.EXE").read_bytes())
    names, _ = catalog_names((path / "RES.RDI").read_bytes())
    root = table((path / "RES.RDA").read_bytes())
    files = container_names((path / "RES.RDR").read_bytes())
    containers = {name: (path / name).read_bytes() for name in files}

    def get(locator):
        return decode_record(locator, containers)[1]

    def group(name):
        return table(get(root[names.index("RDA " + name)]))

    inventory = {}
    timing = {}
    banks = {}
    for name in ("RadSpch", "BrfSpch1", "BrfSpch2"):
        seconds = []
        for i, loc in enumerate(group(name)):
            if loc in (0, 1, 257) or not names[i].startswith("WAV ") or names[i] == "WAV RADHIS":
                continue
            data = get(loc)
            frames, rate = struct.unpack_from("<II", data, 8)
            if data[:8] != b"SFXSTR\0\0" or len(data) != 20 + frames:
                raise ValueError("Unexpected PC speech format")
            inventory[i] = hashlib.sha256(data).digest()
            timing[i] = (frames, rate)
            seconds.append(frames / rate)
        banks[name] = dict(entries=len(seconds), minutes=round(sum(seconds)/60, 3))

    # OriginalImage.mission_selection maps resource ID to a paged handle.
    # 43E48A reads 16-byte rows. 43E594 subtracts seven from the message bank.
    handles = {exe.word(0x51daf4 + 4*(i//256)) + 4*(i % 256): i for i in range(len(names))}
    rad = group("RadSpch")

    def resolve(handle):
        vag = handles[handle]
        wave = u32(get(rad[vag]))
        if not names[vag].startswith("VAG ") or wave not in inventory or not rad[wave]:
            raise ValueError("Unknown radio resource")
        return wave

    lookup = {}
    previous_rows = {}
    replacements = []
    skipped = 0
    for row in range(2048):
        bank, channel, first, last = struct.unpack("<iiII", exe.read(0x507018+16*row, 16))
        if not last:
            break
        if min(bank, channel) < 0:
            skipped += 1
            continue
        # Follow the actual 16-slot stride, including outlying authored indices.
        slot = bank*16 + channel
        if slot in lookup:
            replacements.append(dict(first=previous_rows[slot], last=row, bank_channel=[bank+7, channel],
                                     replaced=[names[i] for i in lookup[slot]]))
        previous_rows[slot] = row
        lookup[slot] = tuple(resolve(h) for h in (first, last) if h)
    else:
        raise ValueError("Missing radio table sentinel")

    selected = list(dict.fromkeys(s["resource_name"][4:] for s in exe.mission_selection(names)))
    text_sections = Counter()
    for n in range(1, 37):
        brief = get(group(f"Brief{n}")[names.index(f"FEB Brief{n}")])
        for section in pointers(brief, 0, 4):
            kind = u32(brief, section+4)
            if kind in (1, 5):
                text_sections[kind] += 1
    totals = Summary()
    families = defaultdict(Summary)
    examples = []
    for key in selected:
        blob = get(group(key)[names.index("MOB Mission")])
        family = key.rstrip("0123456789")
        for i, pair, _, raw, sites in messages(blob, False):
            b, c = pair
            clips = lookup.get((b-7)*16+c, ()) if b >= 7 and c >= 0 else ()
            for summary in (totals, families[family]):
                summary.add(pair, raw, sites, clips)
            if (key == "M1" and i in (0, 1)) or pair == (64, 7) or not clips:
                examples.append(dict(route=key, index=i, bank_channel=pair, sites=sites,
                                     wave_ids=clips, names=[names[x] for x in clips],
                                     frames_rate=[timing[x] for x in clips]))

    # Generic probe only. The PC engine owns a custom movie audio path.
    films = sorted(path.glob("*.MPG"))
    streams = []
    diagnostics = []
    for movie in films:
        probe = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=codec_type,duration",
                                "-of", "json", str(movie)], check=True, capture_output=True)
        if probe.stderr:
            diagnostics.append(movie.name)
        streams.append(json.loads(probe.stdout)["streams"])
    return dict(sha256={n: digest(path/n) for n in ("GPOLICE.EXE","RES.RDA","RES.RDR","RES.RDI",*files)},
                speech=banks, distinct_speech_hashes=len(set(inventory.values())),
                movie_files=len(films), distinct_movie_hashes=len({digest(m) for m in films}),
                feb_section_counts=text_sections, ffprobe_diagnostics=diagnostics,
                generic_audio_streams=sum(t["codec_type"] == "audio" for s in streams for t in s),
                generic_video_minutes=round(sum(float(t["duration"]) for s in streams
                                                for t in s if t["codec_type"] == "video")/60, 3),
                table_rows=row, ignored_negative_rows=skipped, resolved_slots=len(lookup), replacements=replacements,
                distinct_selected_scripts=len(selected), all=totals.result(),
                by_family={k: v.result() for k, v in families.items()}, examples=examples)


def pal():
    disc = MissionDisc(DEFAULT_CUE)
    with disc.track.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as track:
        volume = form1_data(f, 16, 2048)
        filesystem = form1_data(f, u32(volume, 158), u32(volume, 166))
        files = dict(iso_files(f, filesystem))
        return pal_inventory(disc, track, files)


def pal_inventory(disc, track, files):
    banks = {Path(name).name: name for name in files if name.startswith("RADIOXA")}

    def seconds(key):
        # Same XA channel and end-bit rule as presentation_assets.read_xa, no decode.
        name, channel = key
        start, length = files[name]
        count = 0
        coding = None
        for i in range(start, start + (length+2047)//2048):
            head = track[i*2352+16:i*2352+24]
            if len(head) != 8 or head[:4] != head[4:]:
                raise ValueError("Invalid XA header")
            if head[1] == channel and head[2] & 4:
                if head[3] not in (1, 4) or coding not in (None, head[3]):
                    raise ValueError("Unexpected XA format")
                coding = head[3]
                count += 1
                if head[2] & 128:
                    break
        if not count:
            raise ValueError("Missing XA stream")
        return count * (2016/37800 if coding == 1 else 4032/18900)

    def length(keys):
        return dict(streams=len(keys), minutes_including_padding=round(sum(map(seconds, sorted(keys)))/60, 3))

    narration = defaultdict(set)
    pack = AudioPack()
    speakers = Counter()
    fast = 0
    variants = []
    totals = Summary()
    groups = defaultdict(Summary)
    examples = []
    for m in catalog(disc) + movie_catalog(disc):
        if m.category == "story":
            narration["briefing"].add(briefing_source(disc, m))
            voice = debrief_source(disc, m)["voice"]
            narration["debrief"].add((voice["file"], voice["channel"]))
        for i, pair, speaker, raw, sites in messages(disc.resource(m.group, m.script_id), True):
            b, c = pair
            clips = [(banks[radio_file(b)], c)] if c >= 0 else []
            groups[m.category].add(pair, raw, sites, clips)
            if m.category != "movie":
                totals.add(pair, raw, sites, clips)
                if pair in ((44, 14), (103, 2)):
                    variants.append(dict(category=m.category, number=m.number, index=i, bank_channel=pair,
                                         characters=len(raw), sites=sites))
                if clips:
                    speakers[speaker] += 1
                    fast += len(raw) > 20 * max(2, seconds(clips[0]))
            if m.category == "story" and m.number == 1 and i in (0, 17):
                name, channel = clips[0]
                dry = read_xa(track, files[name], channel)
                wet = pack.speech(name, channel, dry)
                examples.append(dict(route="story 1", index=i, bank_channel=pair, speaker=speaker,
                                     sites=sites, streams=clips, original_pcm=PCM.unpack_from(dry),
                                     selected_pcm=PCM.unpack_from(wet), characters=len(raw),
                                     seconds=round(seconds(clips[0]), 3)))
    narration["radio"] = totals.clips
    narration["movie_radio_extra"] = groups["movie"].clips - totals.clips
    narration["cutscene_tracks"] = {(f"MUSICXA/GPCUT{b:03}.XA", c) for b,c in CUTSCENE_TRACKS}
    return dict(bin_sha256=hashlib.sha256(track).hexdigest(), audio_index_sha256=digest(INDEX),
                story_bonus=totals.result(), voiced_speaker_codes=speakers, variant_examples=variants,
                voiced_rows_over_20_chars_per_second_with_two_second_floor=fast,
                by_category={k: v.result() for k, v in groups.items()},
                audio={k: length(v) for k,v in narration.items()}, examples=examples)


if __name__ == "__main__":
    print(json.dumps({"scope": "English static routes and source lengths only. No playback or transcript.",
                      "gp1": pc(), "gp2": pal()}, indent=2))
