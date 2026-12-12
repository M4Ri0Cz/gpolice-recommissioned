# G-Police: Recommissioned — Windows x64

This is an unofficial Windows x64 port of [CynicMimic's G-Police: Recommissioned](https://github.com/CynicMimic/gpolice-recommissioned),
based on upstream Beta 3 (`084455cc868afd4263c7ea6ecf2c9ea7574f9d8b`).
It runs the first game's translated PC OEM executable through the native renderer
on Windows x64. Known graphical artifacts and full-campaign playtesting remain
open. **This is a source distribution, with no public Windows installer or
ready-to-play game download.** You need your own PC OEM v1.19.2 media. Game data,
translated OEM code, snapshots, saves and optional presentation binaries are not
included. Do not upload them.

[Build on Windows](BUILDING.md) · [Install and run](INSTALL.md) ·
[Contribute](CONTRIBUTING.md) · [Issues](https://github.com/M4Ri0Cz/gpolice-recommissioned/issues)
· [Discussions](https://github.com/M4Ri0Cz/gpolice-recommissioned/discussions)

## Status and requirements

The port preserves checked guest memory, all 144 original import handlers,
root-relative file/overlay protection, isolated guest environment variables,
atomic configuration writes and existing save behavior. Beta 3 adds native
geometry, resident city rendering, a render thread, a shadow receiver worker and
a GPU frame limit. Normal shutdown joins workers before destroying the GL context.

You need Windows x64, an OpenGL-capable driver (OpenGL 3.2+ recommended), owned
supported media and the tools in BUILDING. Source defaults use original game art
and contributor-generated settings faces. Optional remastered art/audio is not
required or redistributed. The legacy GL backend retains its upstream limitations;
do not infer that every graphics mode/driver has been tested on Windows.

The preceding integration passed technical/benchmark QA; its Debug and Release
suites each passed 50 tests. Publication/build adapters have their own targeted
checks in [Windows development notes](gp1/docs/WINDOWS.md). A source build can
have different fonts and binary identity and needs its own gameplay acceptance.

## Performance evidence

An i9-13900K / RTX 4090 comparison used two repeats per complete version at each
resolution, the same deterministic mission-1 route/camera/simulation, maximum
traffic and explicit common visual settings. VSync/FPS caps were off. Native
paths, render/receiver threads and GPU frame limit used their automatic defaults.
Bloom, flight blur and the new cockpit shadow effect were off for common visual
scope. Section endpoints drained the GPU: these are completed-render results,
not asynchronous command-submission FPS.

| Resolution | City turn: Beta 2 → Beta 3 | City ahead: Beta 2 → Beta 3 |
| --- | ---: | ---: |
| 1920 × 1080 | 154.8 → 281.8 FPS | 133.5 → 252.2 FPS |
| 3840 × 2160 | 147.6 → 274.3 FPS | 118.8 → 250.2 FPS |

Across four views, mean repeat speedup was 1.38–2.11×. Camera/simulation probes,
settings and premeasurement images matched. Hidden-window silent fixed-step
throughput does not measure display/input latency or guarantee gains in every
mission. On 12 December 2026, the project owner directly confirmed: "Without
VSync it is 78 FPS versus 168 FPS in Beta 3" (translated from Czech). This compares
Windows Beta 2 and Beta 3 during actual mission-9 play on an i9-13900K / RTX 4090.
The owner also confirmed no worsened control response. These are manually
observed FPS readings and input impressions, separate from the controlled A/B
benchmark; they are not a new average-FPS or latency measurement.

## Known issues

- Landing-pad/concrete depth conflicts and other graphical artifacts remain.
  This branch does not claim a z-fighting fix.
- Upstream render-ahead behavior can affect real-window latency; include settings
  and symptoms when reporting it.
- Native command-line paths outside the local code page can fail. Use ASCII
  checkout, build and profile paths. ASCII spaces are supported.
- Availability of all 35 mission resource sets does not prove all missions have
  been completed and accepted on Windows.
- There is no public Windows installer, installation manager or supported
  Windows GP2/GPed build.

## Upstream relationship

`main` follows clean upstream main, `beta-3` preserves upstream Beta 3, and
`windows` adds the Windows work directly above the verified public Beta 3
checkpoint. Targeted future fixes use `fix/*`. Private development history is
not part of this branch's ancestry. Send Windows reports to this fork; upstream
is not assumed to maintain these adaptations.

The [GP1 Linux build guide](gp1/BUILDING.md), [Linux installation guide](gp1/INSTALL.md),
[feature documentation](gp1/docs/README.md) and [sequel/editor guide](gp2/README.md)
remain available. Their Linux installer claims do not apply to Windows.
See [LICENSE](LICENSE.md), [CREDITS](CREDITS.md) and component notices.
