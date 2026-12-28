"""Still texture converter v1. Only the original and the recipe belong to the project."""
from dataclasses import dataclass
from collections import OrderedDict
from threading import Lock
from io import BytesIO
import shutil
import struct
import warnings

import numpy as np
from PIL import Image, ImageOps
from project_storage import require, digest

LIMIT = 16 << 20
PIXELS = 8 << 20
BUDGET = 64 << 20
TARGETS = {"Classic": 256, "Recommissioned": 2048}
DEFAULT = dict(stills=1, target="Recommissioned", width=0, height=0, threshold=0,
               colours=256, dither=False)


def recipe(values):
    require(isinstance(values, dict) and values.keys() == DEFAULT.keys() and
            all(type(values[k]) is type(v) for k,v in DEFAULT.items()) and
            values["stills"] == 1 and values["target"] in TARGETS,
            "Unsupported still texture recipe · reimport in a compatible GPed")
    w,h = values["width"], values["height"]
    limit = TARGETS[values["target"]]
    require((w == h == 0) or (1 <= w <= limit and 1 <= h <= limit),
            f"Use original size or dimensions in 1–{limit}")
    require(values["colours"] in (16,256) and 0 <= values["threshold"] <= 255,
            "Choose 16 or 256 colours and an alpha threshold in 0–255")
    require(values["target"] == "Classic" or (not values["dither"] and values["colours"] == 256),
            "Palette settings apply only to Classic")
    return values


def inspect(data):
    require(0 < len(data) <= LIMIT, "Image must be 1 byte to 16 MiB")
    # Check dimensions before Pillow expands a palette, profile or pixel buffer.
    if data.startswith(b"\x89PNG\r\n\x1a\n"):
        require(len(data)>=45 and data[24] in (1,2,4,8) and data.endswith(b"IEND\xaeB\x60\x82"),
                "Use a complete PNG with at most 8 bits per channel")
        pos = 8
        while pos < len(data):
            n, tag = struct.unpack_from(">I4s", data, pos)
            require(pos+n+12 <= len(data) and tag not in (b"acTL", b"zTXt", b"iTXt", b"iCCP"),
                    "Damaged, animated or compressed-metadata PNG · export a plain still")
            pos += n+12
    elif data.startswith(b"\xff\xd8"):
        require(data.endswith(b"\xff\xd9"), "Incomplete JPEG")
    elif data.startswith(b"BM"):
        require(len(data)>=54 and int.from_bytes(data[28:30],"little") in (8,24)
                and data[30:34] == bytes(4), "Use an uncompressed 8 or 24 bit BMP")
    else:
        require(len(data)>=18 and data[1]==0 and data[2] in (2,10)
                and data[16] in (24,32) and not data[17]&0xc0, "Use PNG, JPEG, BMP or true-colour TGA")
    with Image.open(BytesIO(data), formats=("PNG","JPEG","BMP","TGA")) as im:
        require(0 < im.width <= 8192 and 0 < im.height <= 8192 and im.width*im.height <= PIXELS,
                f"{im.width} × {im.height} exceeds 8192 per axis or 8 Mi pixels")
        require(im.mode in ("1","L","LA","P","RGB","RGBA") and not getattr(im,"is_animated",False),
                f"Unsupported {im.mode} image · export a single RGB or RGBA image")
        require(not im.info.get("icc_profile"), "Export in sRGB without an embedded colour profile")
        w,h = im.size if (im.getexif().get(274,1) if "exif" in im.info else 1) < 5 else im.size[::-1]
        fmt, mode = im.format, im.mode
    with Image.open(BytesIO(data), formats=(fmt,)) as check:
        check.verify()
    return fmt, mode, w, h


def preflight(data, settings, root=None):
    recipe(settings)
    try:
        with warnings.catch_warnings():
            warnings.simplefilter("error")
            fmt,mode,w,h = inspect(data)
    except Exception as exc:
        raise ValueError(f"Cannot read still image · {exc}") from exc
    a,b = settings["width"] or w, settings["height"] or h
    cap = TARGETS[settings["target"]]
    require(max(a,b)<=cap, f"{w} × {h} needs explicit resizing · maximum {cap} per axis")
    # Account for decoder, alpha, quantisation, preview copies and native mip chain.
    working = len(data)*2 + 24*w*h + 40*a*b
    require(working <= 384<<20, "Conversion needs over 384 MiB · choose a smaller size")
    if root:
        require(shutil.disk_usage(root).free >= (32<<20)+3*len(data)+12*a*b,
                "Insufficient free space to stage and recover this import")
    return fmt,mode,w,h,a,b,working


@dataclass(frozen=True)
class Texture:
    descriptor: bytes
    palette: bytes
    bitmap: bytes
    pixels: tuple


def records(im, cfg):
    from media import decode_texture
    w,h = im.size
    if cfg["threshold"]:
        im.putalpha(im.getchannel("A").point([255 if i>=cfg["threshold"] else 0 for i in range(256)]))
    if cfg["target"] == "Classic":
        hist = im.getchannel("A").histogram()
        require(not any(hist[1:255]), "Classic needs binary alpha · choose an explicit threshold (try 128)")
        transparent = int(bool(hist[0]))
        count = cfg["colours"]
        rgb = im.convert("RGB")
        # Reserve zero for holes. Exclude hidden RGB from the palette estimate.
        if transparent:
            rgb.paste((0,0,0),mask=ImageOps.invert(im.getchannel("A")))
        pal = rgb.quantize(colors=count-transparent, dither=Image.Dither.NONE)
        if cfg["dither"]:
            pal = rgb.quantize(palette=pal, dither=Image.Dither.FLOYDSTEINBERG)
        idx = np.asarray(pal).copy()
        require(idx.max() < count-transparent, "Palette index out of range")
        if transparent:
            idx += 1
            idx[np.asarray(im.getchannel("A")) == 0] = 0
        packed = idx.ravel()
        four = count==16 and not packed.size%2
        if four:
            packed = packed[::2] | (packed[1::2]<<4)
        colours = bytes(3*transparent) + bytes(c>>2 for c in pal.getpalette()[:3*(count-transparent)])
        palette = struct.pack("<2H",1,count | (transparent<<15)) + colours.ljust(3*count,b"\0")
        bitmap = struct.pack("<6H",1,w,h,count,9 if four else 18,2 if four else 0)+packed.tobytes()
        desc = struct.pack("<4H6I",w,h,0,4 if four else 0,0xffffff,count,1,2,0,0)
    else:
        # The custom importer expands this private record into WOJWLD5 RGBA.
        palette = b""
        bitmap = struct.pack("<4sHHI",b"RGBA",w,h,1)+im.tobytes()
        desc = struct.pack("<4H6I",w,h,0,0,0xffffff,0,0,2,0,0)
    class Reader:
        project_stills = True
        def resource(self, group, slot):
            return (desc,palette,bitmap)[slot]
    pixels = decode_texture(Reader(),0,0,with_indices=True)
    require(pixels[:2]==(w,h) and len(pixels[2])==4*w*h and pixels[2][3::4]==im.getchannel("A").tobytes(),
            "Native texture failed dimensional or alpha verification")
    if palette:
        require(pixels[3]==idx.tobytes(), "Native palette indices changed during conversion")
    else:
        require(pixels[2]==im.tobytes(), "Native RGBA readback differs")
    return Texture(desc,palette,bitmap,pixels)


def convert(data, cfg, root=None):
    info = preflight(data,cfg,root)
    try:
        with warnings.catch_warnings():
            warnings.simplefilter("error")
            with Image.open(BytesIO(data), formats=(info[0],)) as im:
                source = ImageOps.exif_transpose(im).convert("RGBA")
            require(source.size == info[2:4], "Source dimensions changed")
            target = source.copy() if source.size==info[4:6] else source.resize(info[4:6],Image.Resampling.LANCZOS)
            return info,source,records(target,cfg)
    except Exception as exc:
        raise ValueError(f"Could not convert {info[0]} · {exc}") from exc


# Content-addressed and process-local. Never trust or write a cache in a shared project.
_cache = OrderedDict()
_lock = Lock()


def remember(data,cfg,product):
    key = digest(data),tuple(sorted(cfg.items()))
    with _lock:
        _cache[key] = product
        _cache.move_to_end(key)
        while len(_cache)>4:
            _cache.popitem(last=False)


def clear():
    with _lock:
        _cache.clear()


def product(data, meta):
    require(meta["type"]=="Textures" and digest(data)==meta["sha256"], "Changed image · restore or reimport")
    cfg = recipe(meta["settings"])
    key = meta["sha256"],tuple(sorted(cfg.items()))
    with _lock:
        if key in _cache:
            _cache.move_to_end(key)
            return _cache[key]
    result = convert(data,cfg)[2]
    remember(data,cfg,result)
    return result
