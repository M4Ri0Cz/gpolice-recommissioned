# Preserved user menu artwork

The manifest records five menu composites, one loading composite and five separate C056 development
layers, all byte-preserved. The added 1448×1086 loadout composite is the user's
2026-11-02 input; no separate layers were supplied for that image.

The replacement IDs are 1422 (general), 1434 (debriefing), 1454 (briefing),
6935 (title), 1464 (loadout) and 2037 (loading composite). Disc insertion 1430 retains original artwork.
The pack appends loading artwork after the previous five records, retaining their exact
pixel bytes. `manifest.json` specifies the pack order and current/previous hashes.

The [contributor build](../../BUILDING.md#menu-artwork-and-crt) creates the pack automatically.
Rebuild losslessly with `python3 scripts/build_menu_pack.py --output <new-file>`
from `gp1/`. This requires Pillow and refuses an existing output.
The native reader checks IDs, dimensions, length, CRC and EOF, then uploads
source-sized RGBA textures. No intermediate 640×480 image is created.

The new image fits the centred 4:3 menu canvas. Original text, weapon preview,
input and highlight pulse remain active. Existing layers are stored separately
under `layers/`; the composite inputs are under `replacements/`.
The supplied loading PNG is preserved unchanged. `layers/loading/logo.svg` and
`label.svg` are separate non-destructive crops referencing it; `layout.json`
records their placement against the original loading tiles. The native renderer
uses these same crop coordinates and preserves the image aspect ratio.
`Frontend.Enabled=false` retains original backgrounds and loading tiles. See the
[current implementation guide](../../docs/NATIVE-PRESENTATION.md) for testing,
failure behavior and rollback.
