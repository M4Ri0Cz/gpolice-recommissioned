# G-Police: Recommissioned — Windows

This source update integrates upstream Beta 3 `1002ef5` with Windows x64 support,
shared code, C++17 surface marks, updated effects and upstream projection,
texture-allocation and benchmark-pacing corrections. Independent technical,
gameplay and performance QA passed in the documented scope; Mario confirmed
manual gameplay acceptance. [Validation and limits](gp1/docs/WINDOWS-UPSTREAM1002.md).
No new binary release or public installer accompanies this update.


A native Windows x64 port of [G-Police: Recommissioned](https://github.com/CynicMimic/gpolice-recommissioned), bringing the original 1997 PC game to modern systems with an improved renderer, modern display options and updated controls.

This unofficial fork is based on CynicMimic's Beta 3 development branch.

**Previous published source release: [Windows Beta 3 — Preview 1](https://github.com/M4Ri0Cz/gpolice-recommissioned/releases/tag/windows-beta3-preview.1)** · Source release

## Features

- Native 64-bit Windows support with an OpenGL renderer.
- Widescreen support and modern graphics settings.
- Improved city rendering, multithreaded rendering and shadow processing.
- Original campaign, sound and music.
- Keyboard, mouse and gamepad support.
- Working save/load and persistent game settings.

## Current update performance

Matched 1080p/4K A/B runs against the preceding accepted Windows Beta 3 found no
significant regression (-0.33% / +0.15% completed-frame throughput). All 20 accepted
accelerated runs exited normally. These were hidden-window STEP 7 ms tests, not
normal gameplay FPS. [Settings, effects cost and GP1-010 limits](gp1/docs/WINDOWS-UPSTREAM1002.md#performance-and-gp1-010-scope).

### Historical Beta 2 → first Beta 3 comparison

The following results belong to the earlier Windows Beta 3, not this update.
Beta 3 brings a substantial performance improvement over the previous Windows build, particularly in busy city scenes.

| Resolution | City turn (Beta 2 → Beta 3) | City ahead (Beta 2 → Beta 3) |
| --- | ---: | ---: |
| 1080p | 154.8 → 281.8 FPS | 133.5 → 252.2 FPS |
| 4K | 147.6 → 274.3 FPS | 118.8 → 250.2 FPS |

**Mission 9 playtest: 78 → 168 FPS (+115%)**, with VSync disabled and no noticeable loss of control responsiveness.

Test system: Intel Core i9-13900K / NVIDIA GeForce RTX 4090.

The table shows controlled rendering benchmarks with matching settings, maximum traffic, a fixed simulation step and an offscreen window. Bloom, flight blur and cockpit shadows were disabled. The Mission 9 result is a separate gameplay observation. Performance will vary with the scene, hardware and settings.

[Windows change summary](CHANGELOG-WINDOWS.md)

## Getting started

The current release is **source-only**. A public Windows installer or ready-to-play game package is not available yet.

You will need:

- Windows x64 and an OpenGL-capable graphics driver (OpenGL 3.2+ recommended).
- Your own supported G-Police PC OEM v1.19.2 game media.
- The build tools described in the Windows build guide.

The source build uses original game artwork and audio, with locally generated settings fonts. Original game files, translated OEM code and private optional font/HUD packs
are not included. Unchanged artwork sources already published upstream remain;
see [content provenance](gp1/docs/WINDOWS-UPSTREAM1002.md#limits-and-publication-boundary).

[Download source release](https://github.com/M4Ri0Cz/gpolice-recommissioned/releases) · [Build guide](BUILDING.md) · [Installation and launch instructions](INSTALL.md)

## Known issues

The [previous light-streak issue](https://github.com/M4Ri0Cz/gpolice-recommissioned/issues/1)
is closed; the upstream correction is included. Remaining limits:

- Z-fighting around landing pads and other overlapping surfaces.
- Non-ASCII paths may cause problems. Use ASCII paths for now.
- Full-campaign playtesting and testing across different hardware are ongoing.

## Roadmap

- Improve rendering accuracy and address known bugs.
- Continue performance and compatibility improvements.
- Develop a portable Windows installation manager, keeping downloaded tools, dependencies and game files in the user's chosen location.
- Add Windows support for **G-Police: Weapons of Justice** and **GPed**.

The sequel and mission editor are not yet supported on Windows.

## Community and development

Found a bug or have a suggestion? Open an [issue](https://github.com/M4Ri0Cz/gpolice-recommissioned/issues) or join the [discussions](https://github.com/M4Ri0Cz/gpolice-recommissioned/discussions).

The `windows` branch contains this fork's Windows development. The `main` and `beta-3` branches preserve upstream code.

[Contributing](CONTRIBUTING.md) · [Windows development notes](gp1/docs/WINDOWS.md) · [Upstream documentation](gp1/docs/README.md)

## Credits and license

Special thanks to CynicMimic for the original Recommissioned project and its renderer improvements, and to Psygnosis and the original G-Police development team.

See [CREDITS.md](CREDITS.md) and [LICENSE.md](LICENSE.md) for full attribution and licensing terms.
