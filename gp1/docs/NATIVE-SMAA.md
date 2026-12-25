# Native SMAA option

The optional gameplay SMAA path runs the official three-pass SMAA 1x shader in
the native OpenGL backend: colour-edge detection, blend-weight calculation,
then neighbourhood blending. It operates on a resolved, single-sample scene
colour texture and returns a single-sample framebuffer for presentation.
Frontend/menu frames continue to use no anti-aliasing. SMAA is distinct from
the user's selected 2× MSAA mode and is never substituted for it.

The source shader and lookup textures in the top-level
[`shared/smaa/`](../../shared/smaa) are copied from
[`iryoku/smaa`](https://github.com/iryoku/smaa) at commit
`71c806a838bdd7d517df19192a20f0c61b3ca29d`. The original MIT licence is
retained as [`shared/smaa/LICENSE.txt`](../../shared/smaa/LICENSE.txt). `SMAA.hlsl` contains its GLSL 3
compatibility path; `AreaTex.h` and `SearchTex.h` supply the original lookup
data. [`shared/smaa_shader.inc`](../../shared/smaa_shader.inc) holds the shader text as one C string
literal, and `src/render/native_smaa.c` includes it as the initialiser of
`gp_smaa_shader_source`, so a native build has no runtime data-file dependency.
Weapons of Justice includes the same literal for its own shader string. From the
checkout root, `python3 shared/embed-smaa.py` regenerates it and
`python3 shared/embed-smaa.py --check` verifies it; CTest runs the check as
`smaa-shader-embed`. The two non-ASCII comment bytes were converted to `?`; all
shader code is unchanged.

*Until 17 December 2026* each game vendored its own byte-identical copy (here
`third_party/smaa/`) and embedded it with its own script (here
`scripts/embed_smaa.py`, writing `src/render/native_smaa_shader.inc`). The
shared copy replaced both; the shader string the player compiles is the same
text, and the players built before and after are byte-identical
([record](DEVELOPMENT.md#shared-folder-20261217), [shared folder](../../shared/README.md)).

`gp_smaa_open`, `gp_smaa_apply`, and `gp_smaa_close` require a current OpenGL
3.3 core context. `apply` takes the resolved RGB8/RGBA8 colour texture and
returns an owned output framebuffer. The source texture must use linear
sampling and clamp-to-edge. The module keeps and resizes its three intermediate
textures; the caller must restore its preferred GL state after the pass.

`native-smaa-pixels` verifies a hard diagonal through the real three-pass
pipeline. On the hidden Intel Iris Xe host context it changed 125 pixels and
produced 125 intermediate values. `native-smaa-renderer` verifies full native
gameplay → frontend → gameplay presentation and readback: gameplay produced
125 partial edge pixels, frontend produced zero, four frames presented, the
second identical menu frame reused the frontend command cache, and the second
gameplay frame matched the first. The standalone shader test also passed on
llvmpipe.

## Host 2× MSAA capability

A hidden 16×16 SDL OpenGL 3.3 core context on the host's accelerated Mesa Intel
Iris Xe Graphics (RPL-P), Mesa 26.0.8, allocated **exactly 2 samples** for
both RGB8 colour and DEPTH24 renderbuffers; `glGetError()` was `0x0` for each.
The query source and verbatim results are retained at
`local/stage3/msaa-hardware.c`, `local/stage3/msaa-hardware-host.txt`, and
`local/stage3/glxinfo-host.txt`. The private Xvfb llvmpipe device allocated 4
samples when asked for 2, which the renderer correctly rejects. A complete
2× render-target and gameplay-pixel check on the host is still required.
