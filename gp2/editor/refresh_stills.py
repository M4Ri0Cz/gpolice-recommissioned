"""Refresh only the texture tables of a stopped, private preview world."""
import json
import os
from pathlib import Path
import shutil
import struct
import sys


def rewrite(path, images, masks):
    from gamma_assets import fingerprint
    fmt = struct.Struct("<IIIQ" if masks else "<III")
    found = set()
    temp = path.with_suffix(".next")
    with path.open("rb") as src, temp.open("xb") as dst:
        header = src.read(12 if masks else 40)
        if header[:8] != (b"WOJGAM1\0" if masks else b"WOJWLD5\0"):
            raise ValueError("Unknown preview world version")
        dst.write(header)
        count, = struct.unpack("<I", header[-4:])
        for _ in range(count):
            record = src.read(fmt.size)
            rid,w,h = fmt.unpack(record)[:3]
            size = w*h*(1 if masks else 4)
            if rid in images:
                src.seek(size,1)
                found.add(rid)
                w,h,rgba,indices = images[rid]
                if masks:
                    dst.write(fmt.pack(rid,w,h,fingerprint(rgba)))
                    dst.write(indices.translate(bytes([0])+bytes([1])*255))
                else:
                    dst.write(fmt.pack(rid,w,h))
                    dst.write(rgba)
            else:
                dst.write(record)
                block = src.read(size)
                if len(block)!=size:
                    raise ValueError("Truncated preview image")
                dst.write(block)
        if found!=images.keys():
            raise ValueError("Preview texture IDs changed")
        shutil.copyfileobj(src,dst)
    os.replace(temp,path)


def refresh(root):
    from project import load
    import paint
    folder = root/"world/mission"
    p = load(root/"snapshot.gped")
    slots = json.loads((folder/"stills.json").read_bytes())
    products = paint.products(p)
    if products.keys()!=slots.keys():
        raise ValueError("Changed texture list")
    images = {slots[k]:t.pixels for k,t in products.items()}
    # The worker is stopped. A failure at either step retires the whole session.
    rewrite(folder/"world.bin",images,False)
    rewrite(folder/"gamma.bin",images,True)


if __name__=="__main__":
    refresh(Path(sys.argv[1]))
