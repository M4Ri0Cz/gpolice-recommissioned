# Flight motion blur

<a id="shutter-allocation"></a>
## Flight blur and texture allocation · 14 December 2026

The [queued texture repair](RENDER-THREAD.md#texture-name-pool) applies
automatically. Leave **Options → Graphics Setup → Blur Mode** at the preferred
value. Remastered remains the default on supported hardware. The exposure,
intensity, anti-aliasing and HUD composition are unchanged.

[flight_shutter.inc](../src/render/flight_shutter.inc) rebuilds its targets on
a drawable size change or a switch between single and multiple samples.
Single-sample rendering can use scene depth directly. Multisample rendering
reserves a separate depth texture first. Both request five colour names
together for the sharp view, motion vectors and three reductions that find
the longest trail in nearby pixels. All five must be nonzero before setup
continues. Each framebuffer needs its own name and a complete attachment set.

If allocation fails, the existing cleanup releases partial resources, restores
the scene and keeps the sharp world. Blur stays unavailable until reset by
a toggle or a new session. Look for `Keeping sharp world` in the log. An
incomplete framebuffer now identifies the target, its pixel dimensions,
sample count, framebuffer and texture names and the hexadecimal driver status.
Keep any earlier reservation diagnostic and later [texture handle diagnostic](NATIVE-RENDERER.md#texture-name-checks)
with that log. They report different stages of rendering.
[Repeated resize and toggle checks](TESTING.md#texture-name-pool).
