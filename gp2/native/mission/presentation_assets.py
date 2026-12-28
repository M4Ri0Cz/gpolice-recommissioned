import os
"""Import Back on Patrol's instruments, briefing, radio and Havoc samples."""
import mmap
from pathlib import Path
import struct
import subprocess

from pal_disc import BOOT_NAME, form1_data
from music_assets import export_music, radio_file, script_moods


def iso_files(image, entries, prefix=""):
    position = 0
    while position < len(entries):
        length = entries[position]
        if not length:
            position = (position // 2048 + 1) * 2048
            continue
        row = entries[position:position + length]
        position += length
        if len(row) != length or length < 34:
            raise ValueError("Invalid disc directory record")
        name = row[33:33 + row[32]]
        if name in (b"\x00", b"\x01"):
            continue
        path = prefix + name.decode("ascii").split(";")[0]
        lba = struct.unpack_from("<I", row, 2)[0]
        size = struct.unpack_from("<I", row, 10)[0]
        if row[25] & 2:
            yield from iso_files(image, form1_data(image, lba, size), path + "/")
        else:
            yield path, (lba, size)


def decode_texture(disc, rid, group=4864, *, with_indices=False):
    descriptor = disc.resource(group, rid)
    if getattr(disc, "project_stills", False) and descriptor[16:20] == bytes(4) and len(descriptor)==32:
        image = disc.resource(group, struct.unpack_from("<I", descriptor, 20)[0])
        if image[:4] == b"RGBA":
            w,h,version = struct.unpack_from("<HHI",image,4)
            if (version != 1 or not 0<w<=2048 or not 0<h<=2048 or len(image)!=12+4*w*h
                    or (w,h)!=struct.unpack_from("<HH",descriptor)):
                raise ValueError("Invalid Recommissioned still texture")
            result = w,h,image[12:]
            return (*result,b"\1"*(w*h)) if with_indices else result
    palette, image = [disc.resource(group, i) for i in struct.unpack_from("<II", descriptor, 16)]
    # The image header controls the uploaded texel page. Some 32x16
    # materials reference the same complete 32x32 4-bit page in nine CLUTs.
    width, height = struct.unpack_from("<HH", image, 2)
    count, = struct.unpack_from("<H", palette, 2)
    transparency = bool(count & 0x8000)
    colors = [bytes((*(min(255, (c << 2) | (c >> 4)) for c in rgb),
                      0 if i == 0 and transparency else 255))
              for i, rgb in enumerate(struct.iter_unpack("3B", palette[4:]))]
    data = image[12:]
    if len(data) * 2 == width * height:
        indices = [n for b in data for n in (b & 15, b >> 4)]
    elif len(data) == width * height:
        indices = data
    else:
        raise ValueError(f"Unknown HUD texture packing for {rid}")
    result = width, height, b"".join(colors[n] for n in indices)
    return (*result, bytes(indices)) if with_indices else result


def ffmpeg_executable():
    if os.name != "nt":
        return "ffmpeg"
    path = Path(os.environ.get("WOJ_FFMPEG", ""))
    if not path.is_absolute() or not path.is_file():
        raise ValueError("WOJ_FFMPEG must point to a private absolute FFmpeg executable")
    return str(path)


def decode_audio(data, format_name, rate, channels, sample_frames):
    # FFmpeg's psxstr demuxer signals EIO at end of a raw sector stream.
    # Check the decoded length in addition to the subprocess status.
    proc = subprocess.run([ffmpeg_executable(), "-nostdin", "-v", "quiet", "-f", format_name,
                           "-i", "pipe:0", "-map", "0:a:0", "-c:a", "pcm_s16le",
                           "-f", "s16le", "pipe:1"], input=data, stdout=subprocess.PIPE, check=True)
    if len(proc.stdout) != sample_frames * channels * 2:
        raise ValueError(f"Incomplete {format_name} audio ({len(proc.stdout)} bytes)")
    return struct.pack("<IHHI", rate, channels, 16, sample_frames) + proc.stdout


def read_xa(track, extent, channel):
    lba, size = extent
    blocks = []
    coding = None
    for i in range(lba, lba + (size + 2047) // 2048):
        s = track[i * 2352:(i + 1) * 2352]
        if len(s) != 2352 or s[16:20] != s[20:24]:
            raise ValueError(f"Invalid XA sector {i}")
        if s[17] == channel and s[18] & 4:
            if coding is not None and s[19] != coding:
                raise ValueError("XA format changed within clip")
            coding = s[19]
            blocks.append(s)
            if s[18] & 0x80:
                break
    if not blocks or coding not in (0, 1, 4, 5):
        raise ValueError(f"Missing or unsupported XA audio at {lba} channel {channel}")
    channels = 2 if coding & 1 else 1
    rate = 18900 if coding & 4 else 37800
    return decode_audio(b"".join(blocks), "psxstr", rate, channels, len(blocks) * 4032 // channels)


# SCES-01625 XA distributor file/channel pairs sampled throughout the
# original English briefings at RAM 8004edc8 and 8004eddc. Database briefings
# do not request a narration stream.
STORY_BRIEFING = (
    (126,8),(125,5),(128,0),(127,11),(124,5),(126,11),(127,3),(125,14),(128,1),(128,2),
    (125,10),(124,6),(125,4),(127,10),(126,4),(127,12),(124,10),(127,13),(125,13),(127,6),
    (126,13),(126,12),(128,3),(126,1),(124,8),(128,9),(125,3),(127,0),(126,2),(124,3),
)


def briefing_source(disc,mission):
    if mission.category!="story":
        return None
    bank,channel=STORY_BRIEFING[mission.number-1]
    with disc.track.open("rb") as stream:
        boot=form1_data(stream,*disc.files[BOOT_NAME])
    start,=struct.unpack_from("<I",boot,0x304ac+bank*4)
    base=struct.unpack_from("<I",boot,24)[0]-2048
    filename=boot[start-base:boot.index(0,start-base)].decode("ascii")
    return filename.lstrip("\\").replace("\\","/").split(";")[0],channel


def export_presentation(disc, directory, mission):
    from vehicle_assets import deployment,weapon_names
    from remaster_assets import write_pair, AudioPack
    pack = AudioPack()
    script=disc.resource(mission.group,mission.script_id)
    _,model=deployment(script)
    labels=weapon_names(disc,model)
    (directory/"weapons.txt").write_text("".join(short+"\n" for short,_ in labels),encoding="ascii")
    (directory / "briefing.txt").write_bytes(mission.briefing(disc).encode("latin1"))
    with (directory / "hud.bin").open("wb") as out:
        for rid in [*range(3046, 3066), 4910, 4913, 4914, 4915]:
            if rid not in disc.group(mission.group):
                continue
            w, h, rgba = decode_texture(disc, rid, mission.group)
            out.write(struct.pack("<IHH", rid, w, h) + rgba)
    sounddir = directory / "audio"
    sounddir.mkdir()
    # GAMEGYRO 80117138 selects the engine from the player controller type:
    # Havoc=0, Venom=1, Rhino=2. Resource handles are based at 80040874.
    engine_group, engine_id = {3365: (1260,1265), 782: (1266,1267), 953: (1209,1219)}.get(model,(1260,1262))
    for slug, group, rid in [("engine", engine_group, engine_id), ("cannon", 1260, 1261), ("seeker", 1260, 1263),
                             ("hit", 1209, 1213), ("collision", 1209, 1216), ("select", 1209, 1235), ("radar", 1209, 1230),
                             *[(f"scene-{rid}",1209,rid) for rid in (1219,1220,1222,1227,1238)],
                             *[(f"weapon-{rid}",group,rid) for group,ids in (
                                 (1209,(1212,1213,1221,1224,1225,1226,1231,1233,1234,1236)),
                                 (1242,(1243,1244,1245,1246,1247,1248,1249)),(1253,(1254,1256)),
                                 (1260,(1252,1261,1263,1264)),(1266,(1268,))) for rid in ids]]:
        vag = disc.resource(group, rid)
        nbytes, rate = struct.unpack_from(">II", vag, 12)
        if vag[:4] != b"VAGp" or nbytes + 48 != len(vag):
            raise ValueError(f"Invalid VAG {rid}")
        original = decode_audio(vag, "vag", rate, 1, nbytes // 16 * 28)
        write_pair(sounddir / (slug + ".pcm"), original, pack.effect(vag, original))

    with disc.track.open("rb") as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as track:
        volume = form1_data(stream, 16, 2048)
        root = form1_data(stream, struct.unpack_from("<I", volume, 158)[0], struct.unpack_from("<I", volume, 166)[0])
        files = dict(iso_files(stream, root))
        script = disc.resource(mission.group, mission.script_id)
        moods = script_moods(script)
        if mission.category == "movie":
            moods = sorted(set(moods + [18 + mission.number]))
        export_music(track, files, sounddir, moods)
        from debrief_assets import export_debrief
        export_debrief(disc,mission,directory,track,files,pack)
        voice = briefing_source(disc,mission)
        if voice:
            filename,channel=voice
            original = read_xa(track,files[filename],channel)
            write_pair(sounddir/"briefing.pcm", original, pack.speech(filename,channel,original))
        banks = {Path(name).name: extent for name, extent in files.items() if name.startswith("RADIOXA")}
        n = struct.unpack_from("<H", script, 2)[0]
        messages = struct.unpack_from("<I", script, 12)[0]
        for i, (ptr,) in enumerate(struct.iter_unpack("<I", script[messages:messages + n * 4])):
            bank, channel = struct.unpack_from("<hh", script, ptr + 8)
            if channel >= 0:
                filename = radio_file(bank)
                audio = read_xa(track, banks[filename], channel)
                write_pair(sounddir / f"radio-{i}.pcm", audio, pack.speech(filename,channel,audio))
