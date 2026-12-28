#!/usr/bin/env python3
"""The streak sheet's own smaller copies (verdict 1): crisper strands when the shell is small on the screen.

Level 0 is shell_sheet.sheet() unchanged. Each further level is the 2 x 2 mean of the level above (as that level
is stored, 8 bits), and then, while it is at least 8 texels wide, every texel that is not 0 is moved away from
the mean of itself and its two neighbours across (u, wrapping) by KEEP times its distance from that mean, clamped
to 0..255; the level is then scaled so that its sum is the plain mean's again, and rounded half up. Texels that
are exactly 0 stay 0, so the gaps and the edges stay black. Nothing is
sharpened along the strands (v). Deterministic, numpy only, no game data.

    python3 -B shell_mips.py [out.png]    prints sizes and the SHA-256 of all levels in a row (level 0 first, rows top to bottom)

Bake the levels with the asset tool and upload them as they are; the gamma table, where it is applied, is applied
to each level's texels."""
import hashlib, os, sys
import numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'shells2'))
import shell_sheet as ss

KEEP = 0.9


def levels(top=None, keep=KEEP):
    """List of uint8 arrays, 1,024 x 128 down to 1 x 1 (11 levels)."""
    out = [ss.sheet() if top is None else top]
    while out[-1].shape[0] > 1 or out[-1].shape[1] > 1:
        a = out[-1].astype(np.float64)
        if a.shape[0] > 1:
            a = (a[0::2] + a[1::2]) / 2
        if a.shape[1] > 1:
            a = (a[:, 0::2] + a[:, 1::2]) / 2
        a = np.floor(a + 0.5)                       # the level as a plain mean, 8 bits
        if a.shape[1] >= 8 and keep:
            m = (np.roll(a, 1, 1) + a + np.roll(a, -1, 1)) / 3
            b = np.where(a > 0, np.clip(a + keep * (a - m), 0, 255), 0)
            b = b * (a.sum() / b.sum())             # the level's light stays that of the plain mean
            a = np.where(a > 0, np.clip(np.floor(b + 0.5), 0, 255), 0)
        out.append(a.astype(np.uint8))
    return out


if __name__ == '__main__':
    chain = levels()
    data = b''.join(m.tobytes() for m in chain)
    print('levels', len(chain), [m.shape[::-1] for m in chain], 'bytes', len(data))
    print('sha256 of all levels', hashlib.sha256(data).hexdigest())
    print('sha256 of level 0  ', hashlib.sha256(chain[0].tobytes()).hexdigest())
    print('means of the levels / 255:', [round(float(m.mean()) / 255, 4) for m in chain])
    if len(sys.argv) > 1:
        from PIL import Image
        sheet = np.zeros((sum(m.shape[0] for m in chain[:6]) + 5, chain[0].shape[1]), np.uint8)
        y = 0
        for m in chain[:6]:
            sheet[y:y + m.shape[0], :m.shape[1]] = m
            y += m.shape[0] + 1
        Image.fromarray(sheet).save(sys.argv[1])
