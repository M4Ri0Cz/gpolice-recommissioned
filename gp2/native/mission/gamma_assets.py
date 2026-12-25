"""Preserve palette-index-zero identity for GP1-style gamma (docs/GAMMA.md).

RGBA alone cannot distinguish opaque index zero from an equal palette colour.
The sidecar binds each eligibility mask to the exact unadjusted image.
"""
import json
import struct

from presentation_assets import decode_texture
from cockpit_assets import BUNDLE, TEXTURE_BASE, texture_rgba


def fingerprint(data):
    value = 0xcbf29ce484222325
    for byte in data:
        value = ((value ^ byte) * 0x100000001b3) & 0xffffffffffffffff
    return value


def export_gamma(disc, group, path, extra=None):
    textures = dict(extra or {})
    resources = disc.group(group)
    for rid in resources:
        if disc.resource_type(group, rid) == 118:
            textures[rid] = decode_texture(disc, rid, group, with_indices=True)
    # The world cache also exposes an animation's first frame under its MAT id.
    for rid in resources:
        if disc.resource_type(group, rid) == 2273:
            sequence = disc.resource(group, rid)
            offset, = struct.unpack_from('<I', sequence)
            first, = struct.unpack_from('<I', sequence, offset)
            textures[rid] = textures[first]
    for rid, texture in json.loads(BUNDLE.read_text())['textures'].items():
        textures[TEXTURE_BASE + int(rid)] = (texture['width'], texture['height'],
                                            texture_rgba(texture), bytes.fromhex(texture['pixels']))
    with path.open('wb') as out:
        out.write(b'WOJGAM1\0' + struct.pack('<I', len(textures)))
        for rid, (width, height, rgba, indices) in sorted(textures.items()):
            assert len(indices) == width * height
            out.write(struct.pack('<IIIQ', rid, width, height, fingerprint(rgba)))
            out.write(bytes(int(index != 0) for index in indices))
