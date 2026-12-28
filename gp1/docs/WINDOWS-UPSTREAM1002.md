# Windows GP1 — upstream 1002 integration

For the later local source integration, use [Windows I1–I2](WINDOWS-UPSTREAM-F9D396E.md). This guide records the accepted 1002ef5 checkpoint.

This source update integrates upstream Beta 3
`1002ef5c8358039c971f25a1e55968a027fb2d84` and preserves public Windows and
upstream history. GP1 production code is identical to accepted integration
`43df4b19ddcc67ef01ad85f182733630c9ac240c`. Publication preparation changes
documentation, not that implementation. The earlier installation remains separate.
This is a source update, not a public binary release or installer. GP2 and GPed
retain upstream history; neither is a supported Windows deliverable.

## Source and build ownership

GP1 consumes `gp1/` and top-level `shared/`. Settings body data lives at
`shared/SettingsFont.bin`, with titles at `gp1/src/SettingsTitles.bin`.
The upstream embedding helper makes build-local headers. Contributor bootstrap
uses `--gp1-only`: it makes missing faces from a supplied local font, preserves
existing faces and does not create GP2 fonts. Contributor faces do not claim
official font identity. Private font, HUD and menu-font packs are omitted;
unavailable styles fall back as described in [Graphics Setup](GRAPHICS-MENU.md#hd-presentation).

Upstream `weapon_fx.c`, `surface_marks.cpp` and `presentation_packs.c` join the
production graph. Marks use C++17 and shared mask rules behind a C interface.
C and C++ select the same LLVM/MinGW GNU/UCRT toolchain. Generated-C forced
includes do not leak into C++. A single staging node verifies and copies
`libc++.dll` and `libunwind.dll`; winpthread and SDL staging remains. Runtime
lookup does not require the developer's PATH. See [BUILDING](../../BUILDING.md).

The shared read-only file helper preserves Windows UTF-8 conversion, read-only
mapping and failed-open preservation alongside POSIX/C++ interfaces. Presentation
validation checks the opened handle's type and size, uses 64-bit seeks and finds
packs relative to the executable. Missing or damaged optional packs retain
upstream fallback behaviour. Windows guest memory, ABI and last-error checks,
root-relative file operations, private environment and save overlay remain.
INI publication stays atomic and flushed. Normal guest exit drains and joins
render/receiver workers before deleting the OpenGL context.

`prepare_windows.py` calls the original lift pipeline, selecting Windows Python
through `GPOLICE_PYTHON`. Snapshot reuse requires agreement with a fresh extraction
and semantically equal metadata. Missing outputs are created exclusively;
conflicting or reparse outputs are refused. The pinned framework is reconstructed
by 37 patches across 33 files. OEM translation, snapshot and media stay local.

## Upstream corrections

Upstream implementations are authoritative, with no duplicate local repair.
GP1-008 uses the focal-dependent projection guard and generation checks: six
guarded sites, 58 copies in three translated units. GP1-011 checks its deadline
before unsigned subtraction, with nine scripted-clock cases. GP1-010 uses upstream
texture-name reservations: refills stay within free capacity, preserve reserved
names and retain upstream failure/close semantics. The earlier Windows
[light-streak record](LIGHT-STREAKS.md) is historical, not the current generation
contract. The old optional `GPOLICE_LIGHT_PROBE` build mode is explicitly rejected
by this integration, rather than silently treated as supported.

## Accepted Windows validation

These retained results were reviewed by a separate QA session for the accepted
code and binaries, not rerun during publication preparation. Mario also reported
successful manual gameplay acceptance; this does not establish a new all-mission
completion or particular save milestone.

| Check | Result and boundary |
| --- | --- |
| Independent Debug/Release regression | 67/67 passed in each, no failed or skipped cases with retained exact optional assets present |
| Generation and patches | Two clean generations matched all 178 generated files; 37 patches replayed to 33 framework files |
| Runtime closure | 12 PE modules, 135 import edges in each configuration; app-local DLL identities checked |
| Relocated private installation | Startup/menu outside the development workspace with System32-only PATH; private profile and original installation preserved |
| Campaign entries | 35/35 separate mission entries and normal exits; not 35 completed missions |
| Standard timing | Missions 1, 9, 20 and 35, 480.366 seconds total at 4K including remastered blur and threaded rendering; normal shutdown and no framebuffer-incomplete/stale-texture messages |
| Settings/input | Graphics and key changes committed through OK, retained after restart, changed firing key exercised in mission 9 |
| Presentation/effects | Original/HD 4:3/Recommissioned samples, readable Graphics/Control Setup, HD HUD/CRT, cannon impacts/marks and Low/Medium effects sampled with retained optional packs |

Accepted Release SHA-256:
`68739a9db6a6247eb2260a90f2b62646189353961ff7ebe9bdb7ebe7c1fae360`.
Debug: `a8ce7de1e56e0f39bc926e266d92fafbd05e0700a206761e3db3f1e8216c5116`.
A fresh contributor build, particularly with different embedded fonts, need not
have these identities and does not inherit binary-specific acceptance.

## Performance and GP1-010 scope

Matched hidden-window A/B runs on i9-13900K / RTX 4090 used STEP 7 ms, PACE Off,
VSync Off, maximum traffic, MSAA 4, remastered blur and matched common visual
settings at 1080p and 4K. Camera, position and simulation times matched; full
AI/random state was not hashed. The reference was the previous accepted Windows
Beta 3, not Beta 2. Eight accepted ABBA runs (old/new/new/old at each resolution)
measured completed-frame throughput at GPU completion/readback boundaries,
not asynchronous command submission. Initial sampled RGB images matched.

| Resolution | Previous Beta 3 | Upstream-1002 Windows | Difference |
| --- | ---: | ---: | ---: |
| 1920 × 1080 | 275.18 FPS | 274.26 FPS | -0.33% |
| 3840 × 2160 | 274.59 FPS | 275.00 FPS | +0.15% |

Differences are within observed variation; no speed gain is claimed. CPU-present
cadence medians were approximately 2.98–3.03 ms and P99 6.13–6.205 ms; no measured
frames exceeded 33.33 ms. These are not per-frame GPU latency or monitor scanout
measurements. Separate matched cannon routes measured Low/Medium effects costing
about 0.22–0.25 ms per completed frame against Original (about 4.8–5.3%); this is
not a worst-case battle or isolated GPU-cost estimate.

All 20 accepted accelerated runs (eight ABBA and twelve effects runs) exited
normally with no framebuffer-incomplete/stale-texture/fatal markers. Together
with the standard-timing mission 9 route and texture/shutter fixtures, this
supports the upstream GP1-010 correction on Windows within the tested scope.
**The original mission 9 STEP 14 ms / PACE Off failing route was not rerun in
this acceptance set.** Do not describe that exact reproducer as conclusively
closed by these runs. Accelerated throughput is not normal gameplay FPS.

## Limits and publication boundary

Full campaign completion, a broad hardware/driver matrix, real user-recording
replay and a long soak are not established. Recording format fixtures and copied
profiles were checked without rewriting the original profile. Dummy audio checks
silent execution, not hardware audio quality; manual acceptance is separate.
Landing-pad depth conflicts and other graphical artifacts are not repaired.
No Linux build/runtime result is inferred from Windows validation.

Unchanged source artwork already published at the pinned upstream commit is
preserved with its provenance. This is not an additional license grant for game
data or optional packs. No privately supplied asset, kit, executable, DLL, save,
raw log, capture or OEM translation is added. License and existing credits remain.
A future binary package still needs its own content and dependency review.
