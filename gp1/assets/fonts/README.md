# Preserved font reconstruction finals

<a id="presentation-20261226"></a>
**26 December 2026.** The menu lettering is supplied as [GPoliceMenuFonts.bin.gz](GPoliceMenuFonts.bin.gz). [Build and verify](../../BUILDING.md#menu-artwork-and-crt) before launching. The earlier reconstruction notes describe how the artwork was made.

These are the final reviewed lettering assets from 2026-11-04. Read the [font guide](../../docs/FONT-RECONSTRUCTIONS.md) before editing or applying them. The complete archives contain editable SVG paths, high-resolution PNGs, source extracts, TrueType and WOFF fonts, build tools, validation and review notes. The smaller archives provide only installable TTFs and their readme files.

| Style | Complete editable pack | Fonts only | Preview |
| --- | --- | --- | --- |
| Heavy metallic main-menu A–Z, version 3 | [Menu lettering (reference)](../../docs/HISTORICAL-REFERENCES.md#ref-fd5855f5562e) | [Menu TTF (reference)](../../docs/HISTORICAL-REFERENCES.md#ref-7684ce7b9ddf) | [B/J comparison (reference)](../../docs/HISTORICAL-REFERENCES.md#ref-213992f830f5), [alphabet (reference)](../../docs/HISTORICAL-REFERENCES.md#ref-cc8b29f816b4) |
| Interface and briefing styles, version 4 | [Nine interface faces (reference)](../../docs/HISTORICAL-REFERENCES.md#ref-63b311602bfa) | [Nine TTFs (reference)](../../docs/HISTORICAL-REFERENCES.md#ref-faea30cdc048) | [Overview (reference)](../../docs/HISTORICAL-REFERENCES.md#ref-c943935b0401) |

`SHA256SUMS` records these exact copies. The preserved archives are reconstruction sources; the derived GPoliceMenuFonts.bin now supplies native menu lettering. menu-glyph-layout.json records original character rectangles, and menu-fonts-manifest.json records generated coverage and identity. The OEM game files and prior versions have not been replaced.

The v3 archive records the earlier T and baseline repair. Its per-glyph sizing is superseded by v4; both earlier versions remain available for comparison and rollback.

Interface v4 supersedes v3 stroke sizing with uniform strokes, shared source/runtime punctuation artwork and native texture-cell metrics. The current preview is v4. Earlier v2/v3 archives and their historical notes remain preserved.

## Native graphics controls

`ui/GPInterfaceCondensed-Regular.ttf` and
`ui/GPoliceMenuReconstruction-Regular.ttf` are exact extracted copies from the
accepted v4 interface and v3 menu archives. The initial expanded page used these
files directly; the refinement below supersedes that rendering route. The copies
remain preserved and add no new font design or archive changes.

## Native graphics controls, 2026-11-07 refinement

`ui/GraphicsInterface.bin` repacks the accepted v4 interface glyphs for the
expanded graphics page. It replaces direct TTF rendering on that page, which
used different proportions and spacing. `scripts/build_graphics_font.py` copies
69 glyphs without resampling from the hash-checked runtime pack, preserving the
original width-plus-one advance and five-pixel space. Capitals and digits retain
the original one-pixel destination offset. Additional ASCII punctuation uses
the same archived Interface Condensed vector outlines, at the v4 scale and
baseline. The original pack and source archives are unchanged.

Build with `/usr/bin/python3 scripts/build_graphics_font.py` (Pillow, PyGObject,
Rsvg and Cairo). The fixed-size GPUIF001 file holds 96 byte advances followed by
a 4096 by 1728 alpha atlas, in 16 by 18 logical-pixel cells at 16x detail. The
native loader validates the signature, advances and exact length, expands white
RGBA once and caches its GPU texture. No font installation is needed.
`ui/graphics-font-manifest.json` records exact source/output hashes and coverage.
