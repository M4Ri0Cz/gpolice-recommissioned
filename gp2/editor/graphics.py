"""GPed graphics preferences and translation to the two native INI schemas."""
import configparser
import re
import json
import os
from pathlib import Path
import tempfile

from libraries import xdg

# Each row owns one editor preference. Common native keys use their INI names.
BOOL = ("false", "true")
ANIMATION = {"low": 0, "normal": 4, "high": 2, "extreme": 1}
PAGES = {
    "Picture": [
        ("Graphics.AntiAliasing", "Anti-aliasing", "smaa", "off smaa msaa2 msaa4"),
        ("Graphics.TextureFilteringMode", "Texture filtering", "trilinear",
         "nearest bilinear-original bilinear-sharp trilinear anisotropic2 anisotropic4"),
        ("Graphics.GammaCorrection", "Texture gamma", "normal", "-4 -3 -2 -1 normal +1 +2 +3 +4 +5 +6 +7 +8 +9 +10"),
        ("Graphics.BlurMode", "Flight blur", "remastered", "off original remastered"),
        ("Graphics.BlurIntensity", "Blur intensity (%)", 100, (10, 100)),
        ("Bloom.Enabled", "Selective bloom", "true", BOOL),
        ("Bloom.Strength", "Bloom intensity (%)", 35, (0, 100)),
        ("Graphics.Lensflare", "Lens flare · GP1 and combined", "true", BOOL),
        ("Graphics.Effects", "Effects · GP1", "medium", "original low medium high"),
        ("Graphics.AnimatedTextures", "Animated textures · GP1 and combined", "extreme", "low normal high extreme"),
    ],
    "World": [
        ("Editor.FlightFog", "Use flight range in 3D view", "false", BOOL),
        ("Camera.ViewDepth", "View depth", "further", "original further furthest"),
        ("Editor.PCDepth", "GP1 original depth", "very-far", "near mid far very-far"),
        ("Camera.FurtherScalePercent", "Further range scale (%) · GP1 and combined", 1, (0, 100)),
        ("Camera.UnlockedDrawDistance", "Unlock draw distance", "false", BOOL),
        ("Camera.UnlockedDistanceUnits", "Unlocked distance (units)", 8388608, (1048576, 8388608)),
        ("Graphics.Haze", "Haze", "original", "off original atmospheric"),
        ("Graphics.HazeStrength", "Haze strength (%) · GP2 and combined", 213, (50, 400)),
        ("Graphics.FullDetail", "Full model detail", "true", BOOL),
        ("Graphics.GroundDetail", "Ground detail · GP1", "sharp", "fast sharp full"),
    ],
    "Vehicles": [
        ("Camera.FOVDegrees", "Field of view (4∶3 horizontal)", "80", "original " + " ".join(map(str, range(70, 91)))),
        ("Display.AspectRatio", "Framing", "auto", "auto 4:3"),
        ("Display.GameplayView", "Gameplay view · GP2 and combined", "auto", "auto 4:3"),
        ("Display.Cockpit", "Cockpit · GP2 and combined", "completed", "completed original"),
        ("Shadows.Setting", "Vehicle shadows", "5", "0 1 2 3 4 5"),
        ("Shadows.OpacityPercent", "Shadow opacity (%)", 70, (0, 100)),
        ("Shadows.DrawDistancePercent", "Shadow range (%)", 100, (0, 100)),
        ("Graphics.TrafficDensity", "Traffic density", "high", "low medium high"),
        ("Camera.ExtendCivilianRange", "Extend civilian range", "true", BOOL),
    ],
    "Interface": [
        ("Editor.Layout", "Combined map instruments", "Auto", "Auto GP1 GP2"),
        ("HUD.Visible", "Show HUD", "true", BOOL),
        ("HUD.HDInstruments", "HD instruments", "true", BOOL),
        ("HUD.HDFonts", "HD lettering · GP2 and combined", "true", BOOL),
        ("HUD.LineWidth", "Line width · GP2 and combined", "scaled", "thin scaled"),
        ("HUD.PhosphorIntensity", "Phosphor intensity (%)", 75, (0, 100)),
        ("HUD.ScaleMap", "Scale map labels · GP1", "true", BOOL),
        ("HUD.VectorText", "Vector text fallback · GP1", "true", BOOL),
        ("HUD.TextStrokePercent", "Vector stroke (%) · GP1", 150, (50, 300)),
        ("Overlay.ShowFPS", "Show frame rate", "true", BOOL),
        ("Graphics.HDMenuFonts", "Remastered menus", "true", BOOL),
        ("CRT.Enabled", "CRT presentation", "true", BOOL),
        ("Movies.ScaleToHeight", "Scale movies to height · GP1", "true", BOOL),
        ("Display.ScreenOffsetX", "Screen adjustment X · GP2", 0, (-10, 10)),
        ("Display.ScreenOffsetY", "Screen adjustment Y · GP2", 0, (-10, 10)),
    ],
    "Display": [
        ("Editor.Window", "Play mode", "embedded", "embedded windowed fullscreen"),
        ("Display.ResolutionMode", "Resolution", "fixed", "desktop fixed"),
        ("Display.Width", "Width (pixels)", 1024, (640, 8192)),
        ("Display.Height", "Height (pixels)", 768, (480, 8192)),
        ("Display.Monitor", "Monitor · GP2 and combined", 0, (0, 15)),
        ("Graphics.VSyncMode", "Vertical sync", "off", "off on"),
        ("Graphics.FrameRate", "Frame rate · GP2 and combined", "uncapped", "uncapped original vrr fixed"),
        ("Editor.Limit", "Frame limit (fps)", 60, (30, 1000)),
        ("Graphics.FrameQueue", "Frame queue · GP2 and combined", "1", "driver 1 2 3"),
        ("Display.ScalingFilter", "Scaling filter · GP1", "nearest", "nearest linear sharp integer"),
        ("Native.OpenGLVersion", "Playtest OpenGL ceiling", "auto",
         "auto 1.4 1.5 2.0 2.1 3.0 3.1 3.2 3.3 4.0 4.1 4.2 4.3 4.4 4.5 4.6"),
    ],
}
ROWS = {key: (default, options.split() if isinstance(options, str) else options)
        for page in PAGES.values() for key, _, default, options in page}
DEFAULTS = {key: row[0] for key, row in ROWS.items()}
PC_ONLY = {"Graphics.Effects", "Graphics.Lensflare", "Graphics.AnimatedTextures", "Camera.FurtherScalePercent",
           "Graphics.GroundDetail", "HUD.ScaleMap", "HUD.VectorText", "HUD.TextStrokePercent",
           "Movies.ScaleToHeight", "Display.ScalingFilter"}
SEQUEL_ONLY = {"Graphics.FrameRate", "Graphics.FrameQueue", "Display.Monitor", "Display.GameplayView",
               "Display.Cockpit", "Display.ScreenOffsetX", "Display.ScreenOffsetY", "Display.AspectRatio",
               "Graphics.HazeStrength", "HUD.LineWidth", "HUD.HDInstruments", "HUD.HDFonts",
               "Graphics.HDMenuFonts", "CRT.Enabled"}


def path():
    return xdg("XDG_CONFIG_HOME", ".config") / "gped/graphics.json"


def validate(values):
    if not isinstance(values, dict):
        raise ValueError("Expected graphics preferences")
    result = DEFAULTS.copy()
    for key, (default, options) in ROWS.items():
        value = values.get(key, default)
        if isinstance(default, int):
            valid = type(value) is int and options[0] <= value <= options[1]
        else:
            valid = value in options
        if not valid:
            raise ValueError(f"Invalid setting for {key}")
        result[key] = value
    return result


def read():
    from custom_maps import hud_layout
    profile = DEFAULTS.copy()
    if os.environ.get("GPED_NO_SETTINGS") != "1":
        try:
            profile = validate(json.loads(path().read_text(encoding="utf-8")))
        except FileNotFoundError:
            pass
        except (ValueError, OSError) as error:
            import sys
            print(f"GPed graphics preferences unavailable, using defaults. {error}", file=sys.stderr)
    profile["Editor.Layout"] = hud_layout()
    return profile


def save(values):
    from custom_maps import hud_layout, hud_path, save_layout
    profile = validate(values)
    layout = profile.pop("Editor.Layout")
    target = path()
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile("w", dir=target.parent, delete=False) as stream:
        temp = Path(stream.name)
        try:
            json.dump(profile, stream, indent=2)
            stream.write("\n")
            stream.flush()
            os.fsync(stream.fileno())
            stream.close()
            changed = hud_layout() != layout
            if changed:
                old = hud_path().read_bytes() if hud_path().exists() else None
                save_layout(layout)
            try:
                temp.replace(target)
            except OSError:
                if changed:
                    if old is None:
                        hud_path().unlink(missing_ok=True)
                    else:
                        with tempfile.NamedTemporaryFile(dir=target.parent, delete=False) as undo:
                            undo.write(old)
                        os.replace(undo.name, hud_path())
                raise
        finally:
            temp.unlink(missing_ok=True)


def preset(index):
    """The five native tiers leave display, camera angle and intensity controls alone."""
    hd = "true" if index else "false"
    return {
        "Graphics.AntiAliasing": ("off", "smaa", "smaa", "msaa2", "msaa4")[index],
        "Graphics.TextureFilteringMode": ("nearest", "bilinear-sharp", "trilinear", "anisotropic2", "anisotropic4")[index],
        "Camera.ViewDepth": "further" if index >= 2 else "original",
        "Editor.PCDepth": "very-far", "Camera.UnlockedDrawDistance": "false",
        "Graphics.Haze": "atmospheric" if index >= 3 else "original",
        "Shadows.Setting": str(index + 1), "Graphics.TrafficDensity": "high",
        "Graphics.Effects": ("original", "low", "medium", "high", "high")[index],
        "Graphics.FullDetail": hd, "Graphics.Lensflare": "true", "Graphics.AnimatedTextures": "extreme",
        "Bloom.Enabled": "true" if index >= 2 else "false", "HUD.HDInstruments": hd,
        "HUD.HDFonts": hd, "Graphics.HDMenuFonts": hd, "CRT.Enabled": hd,
    }


def further_black(percent):
    # GP1 gp_world_atmosphere_range, scaled to GP2's original black distance.
    cull = 215000 + (8388608 - 215000) * percent // 100
    return cull - max(20000, cull // 20)


def combined_effects(values):
    distance = 0
    if values["Camera.ViewDepth"] == "further" and values["Camera.UnlockedDrawDistance"] == "false":
        distance = further_black(values["Camera.FurtherScalePercent"]) * 110000 // 195000
    return distance, ANIMATION[values["Graphics.AnimatedTextures"]], int(values["Graphics.Lensflare"] == "true")


def pc_effects_available():
    from media import PC_ROOT
    template = configparser.ConfigParser(interpolation=None)
    template.read(PC_ROOT / "config/GPoliceNative.ini", encoding="utf-8")
    return template.has_option("Graphics", "Effects")


def accepts_effects_high(template):
    """A GP1 player from before 22 December 2026 refuses Effects = high. Its shipped template lists what it accepts."""
    return re.search(r"^; original \| low \| medium \| high\b", template.read_text(encoding="utf-8"), re.M) is not None


def write_ini(target, values, pc_root=None, *, custom=False):
    """Translate a validated snapshot. Only the session copy can be edited by a game."""
    p = validate(values)
    cfg = configparser.ConfigParser(interpolation=None)
    cfg.optionxform = str
    pc = pc_root is not None
    if pc:
        template = pc_root / "config/GPoliceNative.ini"
        if not cfg.read(template, encoding="utf-8"):
            raise ValueError(f"Missing first-game player settings template {template}")
    else:
        cfg["Config"] = {"Version": "1"}
    for key, value in p.items():
        section, name = key.split(".")
        if section == "Editor" or key in (SEQUEL_ONLY if pc else PC_ONLY):
            continue
        # Earlier GP1 players reject unknown keys. The shipped template
        # identifies their supported schema without reading any player INI.
        if pc and key == "Graphics.Effects" and not cfg.has_option(section, name):
            continue
        if not cfg.has_section(section):
            cfg.add_section(section)
        cfg[section][name] = str(value)
    if custom:
        cfg["Graphics"]["Effects"] = p["Graphics.Effects"]
    cfg["Display"]["Fullscreen"] = "true" if p["Editor.Window"] == "fullscreen" else "false"
    if p["Editor.Window"] == "embedded":
        cfg["Display"].update(ResolutionMode="fixed", Width="1024", Height="768")
        if not pc:
            cfg["Display"]["Monitor"] = "0"
    if pc:
        cfg["Native"].update(ConfigVersion="2", Renderer="opengl")
        cfg["Debug"]["LevelSelection"] = "true"
        if "DebugKey" not in cfg:
            cfg.add_section("DebugKey")
        cfg["DebugKey"]["Levels"] = "38"
        cfg["Camera"]["HorPlus"] = "true" if p["Display.AspectRatio"] == "auto" else "false"
        if p["Camera.FOVDegrees"] == "original":
            cfg["Camera"]["FOVDegrees"] = "80"
        if p["Camera.ViewDepth"] == "original":
            cfg["Camera"]["ViewDepth"] = p["Editor.PCDepth"]
        if p["Graphics.BlurMode"] == "original":
            cfg["Graphics"]["BlurMode"] = "off"
        if cfg["Graphics"].get("Effects") == "high" and not accepts_effects_high(template):
            cfg["Graphics"]["Effects"] = "medium"
        cfg["Graphics"]["Preset"] = "custom"
        cfg["HUD"]["Style"] = "hd" if p["HUD.HDInstruments"] == "true" else "original"
        cfg["Frontend"]["Style"] = ("original" if p["Graphics.HDMenuFonts"] == "false"
                                   else "recommissioned" if p["CRT.Enabled"] == "true" else "hd-4x3")
    else:
        if p["Graphics.FrameRate"] == "fixed":
            cfg["Graphics"]["FrameRate"] = str(p["Editor.Limit"])
        if p["Shadows.Setting"] == "1":
            cfg["Shadows"]["Setting"] = "0"
    with target.open("w", encoding="utf-8") as stream:
        cfg.write(stream)


SHARED = {"Graphics.AntiAliasing", "Graphics.TextureFilteringMode", "Graphics.GammaCorrection",
          "Bloom.Enabled", "Bloom.Strength", "Graphics.Lensflare", "Graphics.AnimatedTextures",
          "Camera.ViewDepth", "Camera.FurtherScalePercent", "Camera.UnlockedDrawDistance",
          "Camera.UnlockedDistanceUnits", "Graphics.Haze", "Graphics.HazeStrength", "Graphics.FullDetail",
          "Camera.FOVDegrees", "Display.AspectRatio", "Native.OpenGLVersion"}
LEGACY = (PC_ONLY - SHARED - {"Graphics.Effects"}) | {"Editor.PCDepth"}


def caption(key, name, project):
    if project.get("version", 1) < 2:
        return name
    scope = ("GP1 only" if key in LEGACY else "Editing only" if key == "Editor.FlightFog"
             else "3D + Play" if key in SHARED else "Play only")
    title = {"Editor.Layout":"Instrument style", "Native.OpenGLVersion":"OpenGL ceiling",
             "Shadows.Setting":"Vehicle shadows (1 = off here)"}.get(key, name.split(" · ")[0])
    return title+" · "+scope


def adjustments(v, unavailable, modern):
    reasons = [key.split(".")[-1]+" "+value for key,value in sorted(unavailable) if v[key]==value]
    if not modern:
        reasons.extend(k for k in ("Bloom.Enabled","Graphics.Lensflare","CRT.Enabled") if v[k]=="true")
    return "Unavailable here · "+", ".join(reasons)+" · review before Apply" if reasons else ""


def capabilities(v, preview, project):
    locked = v["Camera.UnlockedDrawDistance"] == "false"
    separate = v["Editor.Window"] != "embedded"
    fixed = separate and v["Display.ResolutionMode"] == "fixed"
    gl = v["Native.OpenGLVersion"]
    modern = gl == "auto" or float(gl) >= 3
    shaders = gl == "auto" or float(gl) >= 2
    unavailable = set()
    custom = project.get("version", 1) >= 2
    live = getattr(preview, "native_caps", None) if custom else None
    if preview and preview.library and not (live and live[0] == gl):
        for count in (2, 4):
            if count not in preview.samples:
                unavailable.add(("Graphics.AntiAliasing", f"msaa{count}"))
            if count > preview.anisotropy:
                unavailable.add(("Graphics.TextureFilteringMode", f"anisotropic{count}"))
    if live and live[0] == gl:
        modern = modern and live[1]
        shaders = shaders and live[2]
        for count in (2, 4):
            if count not in live[4]:
                unavailable.add(("Graphics.AntiAliasing", f"msaa{count}"))
            if count > live[3]:
                unavailable.add(("Graphics.TextureFilteringMode", f"anisotropic{count}"))
    if custom:
        unavailable.add(("Shadows.Setting", "1"))
    if not modern:
        unavailable.update({("Graphics.AntiAliasing","smaa"), ("Graphics.BlurMode","remastered"),
                            ("Graphics.Effects","medium"), ("Graphics.Effects","high")})
    if not shaders:
        unavailable.add(("Graphics.Haze", "atmospheric"))
        unavailable.add(("Camera.ViewDepth", "furthest"))
    enabled = {
        "Graphics.Effects": custom or pc_effects_available(),
        "Display.ResolutionMode": separate, "Display.Monitor": separate,
        "Display.Width": fixed, "Display.Height": fixed,
        "Editor.Limit": v["Graphics.FrameRate"] == "fixed",
        "Camera.ViewDepth": locked, "Editor.PCDepth": locked and v["Camera.ViewDepth"] == "original",
        "Camera.FurtherScalePercent": locked and v["Camera.ViewDepth"] == "further",
        "Camera.UnlockedDistanceUnits": not locked,
        "Graphics.BlurIntensity": modern and v["Graphics.BlurMode"] == "remastered",
        "Graphics.HazeStrength": shaders and v["Graphics.Haze"] == "atmospheric",
        "Graphics.GroundDetail": v["Graphics.FullDetail"] == "true",
        "Bloom.Enabled": modern, "Bloom.Strength": modern and v["Bloom.Enabled"] == "true",
        "Graphics.Lensflare": modern or project.get("game") == "gp1",
        "CRT.Enabled": modern, "Shadows.OpacityPercent": int(v["Shadows.Setting"]) >= 2,
        "Shadows.DrawDistancePercent": int(v["Shadows.Setting"]) >= 2,
        "HUD.TextStrokePercent": v["HUD.VectorText"] == "true",
        "HUD.PhosphorIntensity": shaders and v["HUD.HDInstruments"] == "true",
    }
    if custom:
        enabled.update(dict.fromkeys(LEGACY, False))
        if project["environment"] == "Orbital":
            enabled.update(dict.fromkeys(("Graphics.Haze","Graphics.HazeStrength","Camera.ViewDepth",
                                         "Camera.FurtherScalePercent","Camera.UnlockedDistanceUnits","Editor.FlightFog"), False))
    return enabled, unavailable, modern
