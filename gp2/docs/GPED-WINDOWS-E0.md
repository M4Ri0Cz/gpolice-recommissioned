# Windows GPed E0 — Qt and native OpenGL pilot

E0 starts at GP2 Windows S3 `6a07f53a966dcaf160f1ae79f8ebf54c272a420d`.
The pilot builds the existing native preview library as an opt-in AMD64 DLL
and invokes it from a synthetic PySide6 widget. It uses no game data.

## Context and dependency ownership

The `gped-windows-e0` preset enables only the optional `gped-preview` target.
Build the target explicitly. It stays outside ALL and does not add a route
checker, Custom Player or reference host. Normal Windows campaign presets
keep the pilot off. Linux retains the existing preview targets and resolver.

Qt creates and owns the desktop OpenGL core context and widget destination
framebuffer. The DLL selects its Windows preview-only loader at build time.
This loader checks the calling thread's current WGL context and resolves
functions there, with an OpenGL32 fallback for core Windows exports. It
rejects invalid WGL sentinel addresses. It never uses SDL to create a context
or obtain a proc address in this configuration. The game keeps its existing
SDL path. No new C exports are needed.

The six C functions are still `gped_samples`, `gped_open`, `gped_close`,
`gped_begin`, `gped_finish` and `gped_material`. The ctypes probe declares
their signatures explicitly. The Qt widget makes its context current before
creation, rendering and cleanup. It closes the native target before
destroying the widget or in Qt's direct context-destruction callback. The
caller owns that sequencing, including reparenting. The raw pointer is
scoped to one widget context and must never be passed to another one.
A current desktop OpenGL 3.2+ context and required functions are checked
before GL work. There is no global function-pointer cache.

## Build and stage the preview DLL

From the root of the isolated tree, use the toolchain and environment in the
[joint build guide](../../BUILDING.md#windows-gp2-and-gped). Prepare the
[GP2 cockpit, UI and disc-audio inputs](../README.md#prepare-your-game-libraries)
before opening a real project in GPed. The synthetic E0 pilot itself needs no
game data.

With `$env:LLVM_MINGW_ROOT` pointing at the pinned compiler and `$deps`
set to the existing compatible GP2 vcpkg prefix, run:

```powershell
$build = 'build/gped-windows-e0'
python -B gp2/tools/check-windows-i3.py --prepare $build
cmake --preset gped-windows-e0 -S gp2 "-DVCPKG_MANIFEST_INSTALL=OFF" "-DVCPKG_INSTALLED_DIR=$deps"
cmake --build $build --target gped-preview --parallel 2
```

Continue after all three commands succeed. The E0 build directory contains the
DLL and import library. Loading the DLL additionally requires `libc++.dll`
and `libunwind.dll` from the same pinned Win64 UCRT toolchain. Stage all
three runtime files in a new private directory:

```powershell
$previewStage = Join-Path (Resolve-Path build).Path 'gped-preview-runtime'
New-Item -ItemType Directory -Path $previewStage -ErrorAction Stop | Out-Null
$compilerDlls = Join-Path $env:LLVM_MINGW_ROOT 'x86_64-w64-mingw32/bin'
Copy-Item -LiteralPath (Join-Path $build 'gped-preview.dll') -Destination $previewStage -ErrorAction Stop
Copy-Item -LiteralPath (Join-Path $compilerDlls 'libc++.dll') -Destination $previewStage -ErrorAction Stop
Copy-Item -LiteralPath (Join-Path $compilerDlls 'libunwind.dll') -Destination $previewStage -ErrorAction Stop
$env:GPED_PREVIEW_DLL = Join-Path $previewStage 'gped-preview.dll'
```

Launch GPed from that shell with the local Python and role paths described
in the joint build guide. The staged DLLs resolve without a compiler PATH.
The editor creates and owns its WGL context. This is basic Qt preview;
the Windows Custom Player still reports `preview=0`.

## Historical E0 pilot observations

The original pilot used project-local PySide6 Essentials and Shiboken 6.10.2,
an isolated DLL stage and a System32-only PATH. Its PE check verified AMD64
and exactly six named exports. The DLL imports OpenGL32 without SDL.

The probe rendered 60 real Qt destination frames on a GeForce RTX 4090,
using NVIDIA OpenGL 3.2 core. It verified alternating clear colors through
native SMAA and 2x MSAA. Each of twenty cycles undocked, resized, docked
and then closed and recreated the widget. It read back the destination
pixels for each phase. It counted 60 native target opens and closes, 21
widget destructions and no current WGL context after cleanup. The probe
also exercised the CPU material entry and verified rejection without a
current context before and after the cycles. These counts cover the ownership
observed by the probe. They are not a driver heap or VRAM soak measurement.
The log, framebuffer image, PE identities and command inputs are in the
private E0 evidence manifest.

Normal Windows Debug and Release configured successfully and their
registered campaign graph checks passed. The private evidence includes
both JUnit results. The E0 build did not need a new game build or Linux run.

## Risks and stage boundary

Only the tested desktop Windows OpenGL/WGL driver is covered. Qt software
GL, OpenGL ES, other GPU drivers and lower GL versions require separate
qualification. A real missing-function driver was not injected. The no-current
negative test and the implemented version/function gate are separate evidence.
The pilot does not exercise editor project storage, arbitrary editor UI,
player routing, real map rendering, shared-memory live preview, F5 embedding
or packaging for public use. No licensing clearance follows from the
development wheels. Independent QA and the Lead's decision precede E1.
