"""The viewport owns the context. The native player library owns its GL render targets."""
import ctypes as C
import math
import os
from pathlib import Path
import sys

from graphics import ROWS, combined_effects, further_black
from media import GP2_BINARY, ROOT


def library_path():
    from desktop_io import PREVIEW_LIBRARY as name
    if os.name == "nt" and (value := os.environ.get("GPED_PREVIEW_DLL")):
        path = Path(value)
        if not path.is_absolute():
            raise ValueError("GPED_PREVIEW_DLL must be an absolute path")
        return path
    path = ROOT / "build" / name
    return path if path.is_file() else GP2_BINARY.with_name(name)


def check_install():
    from road_routes import CHECKER
    if not CHECKER.is_file() or not os.access(CHECKER,os.X_OK):
        raise ValueError("Missing City route checker. Install gped-routes.")
    lib = C.CDLL(str(library_path()))
    for name in ("open","close","begin","finish","material","samples"):
        if not hasattr(lib,"gped_"+name):
            raise ValueError("Incompatible GPed preview library. Rebuild the editor components.")


class Preview:
    def __init__(self, gl):
        self.gl = gl
        self.target = None
        self.library = None
        self.samples = set()
        self.anisotropy = 1
        self.options = None
        count = C.c_int()
        gl.GetIntegerv(0x821D, C.byref(count))
        if any(gl.GetStringi(0x1F03, i) in (b"GL_EXT_texture_filter_anisotropic", b"GL_ARB_texture_filter_anisotropic")
               for i in range(count.value)):
            gl.GetIntegerv(0x84FF, C.byref(count))
            self.anisotropy = count.value
        try:
            lib = C.CDLL(str(library_path()))
            i, ptr = C.c_int, C.c_void_p
            for func, result, args in (
                ("gped_open", ptr, [i, i, i]), ("gped_close", None, [ptr]),
                ("gped_begin", i, [ptr, i, i]), ("gped_finish", None, [ptr, i, i, i, i, i]),
                ("gped_material", None, [i, i, i, ptr, ptr, i]), ("gped_samples", i, [i])):
                fn = getattr(lib, func)
                fn.argtypes, fn.restype = args, result
            self.samples = {n for n in (2, 4) if lib.gped_samples(n)}
            self.library = lib
        except (AttributeError, OSError) as error:
            print(f"GPed preview effects unavailable. Rebuild the native player. {error}", file=sys.stderr)

    def close(self):
        if self.target:
            self.library.gped_close(self.target)
            self.target = None

    def configure(self, values, combined):
        self.close()
        self.options = values, combined
        self.gamma = int(values["Graphics.GammaCorrection"].replace("normal", "0"))
        self.filter = values["Graphics.TextureFilteringMode"]
        self.af = int(self.filter[-1]) if self.filter.startswith("anisotropic") else 1
        if self.af > self.anisotropy:
            print("GPed preview uses trilinear filtering. Requested anisotropy unavailable.", file=sys.stderr)
            self.af = 1
        if self.library:
            aa = ROWS["Graphics.AntiAliasing"][1].index(values["Graphics.AntiAliasing"])
            gain = values["Bloom.Strength"] if values["Bloom.Enabled"] == "true" else 0
            flare = combined and values["Graphics.Lensflare"] == "true"
            self.target = self.library.gped_open(aa, gain, flare)

    def begin(self, width, height):
        return self.library.gped_begin(self.target, width, height) if self.target else -1

    def finish(self, destination, rect):
        if destination >= 0:
            self.library.gped_finish(self.target, destination, *rect)

    def upload(self, mat, w, h, rgba, indices):
        g = self.gl
        image = C.create_string_buffer(rgba, w*h*4)
        mask = (C.c_ubyte * (w*h))()
        if self.library and mat is not None:
            self.library.gped_material(mat, w, h, image, mask, self.gamma)
            if indices is not None:
                import numpy as np
                original = np.frombuffer(rgba, dtype="u1").reshape(-1, 4)
                adjusted = np.frombuffer(image, dtype="u1").reshape(-1, 4)
                zero = np.frombuffer(indices, dtype="u1") == 0
                adjusted[zero] = original[zero]
        nearest, linear = 0x2600, 0x2601
        mag = linear if self.filter == "bilinear-original" else nearest
        mini = nearest if self.filter == "nearest" else linear if self.filter.startswith("bilinear") else 0x2703
        textures = []
        g.PixelStorei(0x0CF5, 1)
        for fmt, data in ((0x1908, image), (0x1903, mask)):
            textures.append(g.name("Textures"))
            g.BindTexture(3553, textures[-1])
            g.TexImage2D(3553, 0, fmt, w, h, 0, fmt, 0x1401, data)
            g.TexParameteri(3553, 0x2800, mag)
            g.TexParameteri(3553, 0x2801, mini)
            if self.af > 1:
                g.TexParameteri(3553, 0x84FE, self.af)
            if mini == 0x2703:
                g.GenerateMipmap(3553)
        g.PixelStorei(0x0CF5, 4)
        return textures


def view_rect(values, width, height):
    if values["Display.AspectRatio"] == "auto":
        return 0, 0, width, height
    w, h = max(1, min(width, height*4//3)), max(1, min(height, width*3//4))
    return (width-w)//2, (height-h)//2, w, h


def projection(values, city, pc):
    angle = values["Camera.FOVDegrees"]
    if angle == "original" and not pc:
        tangent = 160/250 if city else 256/425
    else:
        tangent = math.tan(math.radians(80 if angle == "original" else int(angle))/2)
    return 4/3/tangent


def furthest_footprint(values, region):
    # The region includes one cell beyond each playable wall, as in both games.
    if (region and values["Camera.UnlockedDrawDistance"] == "false"
            and values["Camera.ViewDepth"] == "furthest"
            and 3 <= region.columns <= 64 and 3 <= region.rows <= 64):
        return 131072 * math.sqrt(region.columns * region.rows)
    return 0


def flight_far_plane(black, footprint, pc):
    if footprint:
        return max(296736 if pc else 0, math.ceil(black) + 20000)
    return black * 131072 / 110000


def flight_range(values, pc, combined, region=None):
    if values["Camera.UnlockedDrawDistance"] == "true":
        black = values["Camera.UnlockedDistanceUnits"]
        return (black-20000 if pc else black*100//110), black, True
    if values["Camera.ViewDepth"] == "original":
        return (175000, 195000, True) if pc else (100000, 110000, False)
    footprint = furthest_footprint(values, region)
    if footprint:
        # Match the shared dome_range.h trade D curve in the Python preview.
        start = footprint * math.sqrt(math.log(1 / .545) / 3)
        end = footprint * math.sqrt(math.log(1 / .34) / 3)
        return (start, end, True) if pc else (round(start), math.ceil(end), True)
    if pc:
        black = further_black(values["Camera.FurtherScalePercent"])
        return black*175//195, black, True
    black = combined_effects(values)[0] if combined and values["Camera.ViewDepth"] == "further" else 276736*110000//195000
    return black*100//110, black, True
