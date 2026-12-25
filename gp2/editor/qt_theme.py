"""Colour roles for GPed's Qt workspace, independent of widget geometry."""
from dataclasses import dataclass
from PySide6.QtGui import QColor, QPalette
from PySide6.QtWidgets import QApplication
from view_colours import PlanColours, ElevationColours


@dataclass(frozen=True)
class ActionColours:
    background: str
    text: str
    border: str
    icon: str


@dataclass(frozen=True)
class Theme:
    name: str
    plan: PlanColours
    elevation: ElevationColours
    # Header letters follow the transform handles, with dark inks on pale chrome.
    axes: tuple[str, str, str] | None = ("#ff9f92", "#95dfa5", "#86c7ff")
    # Unspecified colour roles inherit the original Graphite palette.
    text: str = "#e6edf5"
    surface: str = "#303841"
    chrome: str = "#252c34"
    toolbar: str = "#27303a"
    rail: str = "#252d36"
    splitter: str = "#20262c"
    separator: str = "#465463"
    rule: str = "#43505f"
    tab_border: str = "#465363"
    status: str = "#c3d3e3"
    category: str = "#9fc9ed"
    field: str = "#222a33"
    field_border: str = "#4d5966"
    field_focus: str = "#82bef2"
    alternate: str = "#34404b"
    disabled: str = "#9caaba"
    selection: str = "#235681"
    selection_text: str = "#ffffff"
    menu_border: str = "#4d5b6a"
    button: str = "#36414c"
    button_border: str = "#51606e"
    button_hover: str = "#445568"
    button_focus: str = "#ffe3a2"
    checked: str = "#204e76"
    checked_text: str = "#ffffff"
    checked_border: str = "#76baff"
    primary: str = "#245887"
    primary_text: str = "#ffffff"
    warning: str = "#ee9950"
    workshop_title: str = "#b6dcff"
    target: str = "#242e38"
    pane: str = "#28313b"
    pane_border: str = "#455260"
    pane_active: str = "#69b8fc"
    pane_text: str = "#deeaf6"
    pane_label: str = "#a1d5ff"
    pane_hover: str = "#435466"
    readout: str = "#b3c4d6"
    # Custom-painted buttons, tool icons and dock controls.
    command: str = "#e5edf5"
    tile: str = "#353e48"
    tile_border: str = "#495563"
    tile_hover: str = "#414e5e"
    hover_border: str = "#68849e"
    active_text: str = "#f4faff"
    active_accent: str = "#81c6ff"
    accent: str = "#91caff"
    icon: str = "#98ceff"
    tool_fill: str = "#98ceff"
    tool_outline: str = "#17324c"
    focus: str = "#ffdf94"
    inactive: str = "#a0acb9"
    inactive_icon: str = "#80909f"
    inactive_tile: str = "#2e363f"
    inactive_border: str = "#3b4550"
    glyph: str = "#c6d4e2"
    float_hover: str = "#476386"
    close_hover: str = "#9a4642"
    play: ActionColours = ActionColours("#184d48", "#c2f5e6", "#488e81", "#81e1c4")
    stop: ActionColours = ActionColours("#653b39", "#ffd8cf", "#da8678", "#ffa994")


RECOMMISSIONED = Theme(
    "Recommissioned",
    plan=PlanColours(
        background="#0e2028", grid="#77b6c6", bounds="#71b5bc", legend="#0c202b",
        lettering="#b4d7df", link="#9ce5d7", ground="#203940", road="#10252d",
        lane="#799caa", bridge="#3bb5d0", building="#365861", outline="#587f85",
    ),
    elevation=ElevationColours(
        background="#a1b0b6", minor="#8d9fa6", major="#788e97", bounds="#486975",
        terrain="#304f5b", mesh="#395d6a", selected="#102f44", link="#24575a",
        legend="#132932", lettering="#112831",
    ),
)

LIGHT = Theme(
    "Corsair (Light)",
    plan=PlanColours(
        background="#233044", grid="#a7bee6", bounds="#93b6e9", legend="#182438",
        lettering="#d5e3fa", link="#b8d9ff", ground="#354762", road="#1e2d43",
        lane="#849cbc", bridge="#5da8e3", building="#4c627d", outline="#708ba9",
    ),
    elevation=ElevationColours(
        background="#bdc8d5", minor="#a7b4c5", major="#8f9fb4", bounds="#586f8d",
        terrain="#3d526e", mesh="#465d7d", selected="#162e61", link="#34588a",
        legend="#19283f", lettering="#1f304b",
    ),
    axes=("#8b282d", "#135a39", "#154d93"),
    text="#222938", surface="#dfe3e8", chrome="#d5d9e0", toolbar="#e5e8ec",
    rail="#d6dbe2", splitter="#b3bbc6", separator="#b6beca", rule="#b1bac7",
    tab_border="#aeb8c6", status="#394559", category="#394964",
    field="#ebeef1", field_border="#99a5b6", field_focus="#2058c6", alternate="#dfe5eb",
    disabled="#596475", selection="#2559b6", selection_text="#ffffff", menu_border="#9ba6b7",
    button="#e9ecf0", button_border="#a2adbd", button_hover="#cedcf3", button_focus="#2058c6",
    checked="#c7dafa", checked_text="#143c85", checked_border="#4774c6",
    primary="#2457b7", warning="#934100", workshop_title="#254d94", target="#ebeef1",
    pane="#d3d9e2", pane_border="#a0aaba", pane_active="#3567ca", pane_text="#334158",
    pane_label="#143e90", pane_hover="#c2cfe5", readout="#414e62",
    command="#253044", tile="#e7eaee", tile_border="#b2bdcb", tile_hover="#cddcf4",
    hover_border="#728db8", active_text="#123d89", active_accent="#2459b8",
    accent="#325baa", icon="#354f78", tool_fill="#84b4ff", tool_outline="#213e72",
    focus="#123d90", inactive="#5b6677", inactive_icon="#69788d",
    inactive_tile="#dadee5", inactive_border="#bec7d3", glyph="#44536b",
    float_hover="#3563ac", close_hover="#b63848",
    play=ActionColours("#087459", "#ffffff", "#05664f", "#d4fff0"),
    stop=ActionColours("#b32d43", "#ffffff", "#962338", "#ffe4e6"),
)

DARK = Theme(
    "Corsair (Dark)",
    plan=PlanColours(
        background="#101d26", grid="#82a1cc", bounds="#799acc", legend="#101a2c",
        lettering="#bfcee7", link="#9cc6ff", ground="#243249", road="#111c2e",
        lane="#7086a7", bridge="#518fd7", building="#374969", outline="#596f93",
    ),
    elevation=ElevationColours(
        background="#929ca6", minor="#828d98", major="#707d89", bounds="#48596e",
        terrain="#2f4059", mesh="#344862", selected="#11274e", link="#2a476b",
        legend="#131e30", lettering="#111f32",
    ),
    text="#e3e6ee", surface="#24262d", chrome="#191b20", toolbar="#202229",
    rail="#1b1d23", splitter="#111217", separator="#414550", rule="#373b46",
    tab_border="#404450", status="#bec5d5", category="#abb6cf",
    field="#17191f", field_border="#494e5d", field_focus="#91acff", alternate="#21242d",
    disabled="#969fb2", selection="#405da8", selection_text="#ffffff", menu_border="#515668",
    button="#30333d", button_border="#4b5060", button_hover="#3b4255", button_focus="#afc1ff",
    checked="#303f69", checked_text="#eff3ff", checked_border="#7d9fff",
    primary="#395dbb", warning="#ffbc78", workshop_title="#c1d1ff", target="#191c23",
    pane="#20232b", pane_border="#3f4452", pane_active="#80a2ff", pane_text="#d7deec",
    pane_label="#bbceff", pane_hover="#353c4c", readout="#b3bdd2",
    command="#e1e6f0", tile="#292c35", tile_border="#404551", tile_hover="#363c4d",
    hover_border="#63779c", active_text="#f1f5ff", active_accent="#94b3ff",
    accent="#94adf9", icon="#bacafa", tool_fill="#adc5ff", tool_outline="#162448",
    focus="#ffcf83", inactive="#98a1b4", inactive_icon="#8691a8",
    inactive_tile="#22252d", inactive_border="#343844", glyph="#b4bfd4",
    float_hover="#445e9c", close_hover="#a53649",
    play=ActionColours("#114539", "#c6ffeb", "#347965", "#63e4bb"),
    stop=ActionColours("#542933", "#ffe0e4", "#a65262", "#ff9aa7"),
)

# UnrealEd 2.0 editor defaults include 163 grey, 119 grid axes, navy
# world bounds and blue additive wires. All three projections use paper.
CLASSIC_SELECTION = "#303b9f"

UNREALED = Theme(
    "UnrealED",
    plan=PlanColours(
        background="#a3a3a3", grid="#777777", bounds="#00006b", legend="#191933",
        lettering="#eeeeff", link="#00007f", ground="#a3a3a3", road="#7e7e84",
        lane="#e1e1e1", bridge="#7f7fff", building="#8282a3", outline="#00007f",
        ink="#000040", light=True, selection=CLASSIC_SELECTION,
    ),
    elevation=ElevationColours(
        background="#a3a3a3", minor="#919191", major="#808080", bounds="#00006b",
        terrain="#33337a", mesh="#7f3f00", selected=CLASSIC_SELECTION, link="#00007f",
        legend="#191933", lettering="#111122", axis="#777777",
    ),
    axes=None,
    text="#101010", surface="#c0c0c0", chrome="#c0c0c0", toolbar="#c0c0c0",
    rail="#c0c0c0", splitter="#707070", separator="#808080", rule="#808080",
    tab_border="#808080", status="#101010", category="#00006b",
    field="#ffffff", field_border="#777777", field_focus=CLASSIC_SELECTION, alternate="#e8e8e8",
    disabled="#545454", selection=CLASSIC_SELECTION, selection_text="#ffffff", menu_border="#606060",
    button="#d4d0c8", button_border="#808080", button_hover="#dedede", button_focus=CLASSIC_SELECTION,
    checked=CLASSIC_SELECTION, checked_text="#ffffff", checked_border="#1a235f",
    primary=CLASSIC_SELECTION, warning="#8a2600", workshop_title="#00007f", target="#d4d0c8",
    pane="#c0c0c0", pane_border="#777777", pane_active=CLASSIC_SELECTION, pane_text="#101010",
    pane_label=CLASSIC_SELECTION, pane_hover="#dedede", readout="#101010",
    command="#101010", tile="#d4d0c8", tile_border="#808080", tile_hover="#e7e5e0",
    hover_border="#00007f", active_text="#ffffff", active_accent="#ffff80",
    accent="#00007f", icon="#00007f", tool_fill="#7f7fff", tool_outline="#00003f",
    focus="#9c2700", inactive="#555555", inactive_icon="#666666",
    inactive_tile="#c0c0c0", inactive_border="#999999", glyph="#161616",
    float_hover=CLASSIC_SELECTION, close_hover="#990000",
    play=ActionColours("#d4d0c8", "#003b00", "#808080", "#007000"),
    stop=ActionColours("#d4d0c8", "#800000", "#808080", "#a30000"),
)

NAMED = {t.name: t for t in (RECOMMISSIONED, LIGHT, DARK, UNREALED)}
CHOICES = (*NAMED, "System")
DEFAULT_THEME = DARK


def theme_name(value):
    # Preserve the old explicit choice independently of the first-run default.
    if value == "Graphite":
        return RECOMMISSIONED.name
    return value if value in CHOICES else DEFAULT_THEME.name


def system_theme(p):
    """Use the desktop colours with the same shapes and spacing as the named themes."""
    text, base = p.windowText().color().name(), p.base().color().name()
    panel, button = p.window().color().name(), p.button().color().name()
    edge, quiet = p.mid().color().name(), p.color(QPalette.Disabled, QPalette.Text).name()
    fill, ink = p.highlight().color().name(), p.highlightedText().color().name()
    active = ActionColours(fill, ink, fill, ink)
    drawing = LIGHT if p.window().color().lightness() >= 128 else DARK
    return Theme(
        "System", plan=drawing.plan, elevation=drawing.elevation, axes=None,
        text=text, surface=panel, chrome=panel, toolbar=panel, rail=panel,
        splitter=edge, separator=edge, rule=edge, tab_border=edge, status=text, category=text,
        field=base, field_border=edge, field_focus=fill, alternate=p.alternateBase().color().name(),
        disabled=quiet, selection=fill, selection_text=ink, menu_border=edge, button=button,
        button_border=edge, button_hover=base, button_focus=fill, checked=fill, checked_text=ink,
        checked_border=fill, primary=fill, primary_text=ink, warning=text, workshop_title=text,
        target=base, pane=panel, pane_border=edge, pane_active=fill, pane_text=text,
        pane_label=text, pane_hover=base, readout=text, command=text, tile=button, tile_border=edge,
        tile_hover=base, hover_border=fill, active_text=ink, active_accent=ink, accent=text,
        icon=text, tool_fill=fill, tool_outline=text, focus=fill, inactive=quiet, inactive_icon=quiet,
        inactive_tile=panel, inactive_border=edge, glyph=text, float_hover=fill, play=active, stop=active,
    )


def apply_palette(value):
    """Cover Qt-painted controls and popups as well as styled editor widgets."""
    app = QApplication.instance()
    if not hasattr(app, "_gped_system_palette"):
        app._gped_system_palette = QPalette(app.palette())
    p = QPalette(app._gped_system_palette)
    name = theme_name(value)
    t = system_theme(p) if name == "System" else NAMED[name]
    if t in (LIGHT, DARK, UNREALED):
        for role, colour in (
            (QPalette.Window, t.surface), (QPalette.WindowText, t.text),
            (QPalette.Base, t.field), (QPalette.AlternateBase, t.alternate),
            (QPalette.Text, t.text), (QPalette.PlaceholderText, t.disabled),
            (QPalette.Button, t.button), (QPalette.ButtonText, t.command),
            (QPalette.ToolTipBase, t.field), (QPalette.ToolTipText, t.text),
            (QPalette.Highlight, t.selection), (QPalette.HighlightedText, t.selection_text),
            (QPalette.Link, t.accent), (QPalette.LinkVisited, t.workshop_title),
            (QPalette.Mid, t.field_border), (QPalette.Midlight, t.button_hover),
            (QPalette.Light, t.tile), (QPalette.Dark, t.rule), (QPalette.Shadow, t.splitter),
        ):
            p.setColor(role, QColor(colour))
        if hasattr(QPalette, "Accent"):
            p.setColor(QPalette.Accent, QColor(t.pane_active))
        for role in (QPalette.Text, QPalette.WindowText, QPalette.ButtonText):
            p.setColor(QPalette.Disabled, role, QColor(t.disabled))
    if app.palette() != p:
        app.setPalette(p)
    return t
