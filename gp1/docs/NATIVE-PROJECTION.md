# Native Hor+ and baseline FOV

<a id="object-projection"></a>
## Object projection at large focal scales

A small distant light can jump from one side of the picture to the other.
If only one corner jumps, the polygon stretches across the intervening pixels.
The problem occurs before OpenGL sees the geometry. It can affect either axis.
The [community report and proposed bound](../../CREDITS.md#port-contributors)
led to the same automatic correction on both Linux builds, including the legacy
renderer. Players can keep their usual field of view, resolution and effects.

### Why the old limit failed

The original object setup halves a signed translation until its magnitude is
at most 6,500,000. It records how many arithmetic right shifts it used. For each
axis, let T be the original translation, v the signed 16-bit local coordinate,
F the signed 16-bit scale for this axis, s the number of shifts and D the
combined depth. The ordinary path computes the following quantities, in order.

```text
product   = (T >> s) × F
numerator = product + ((v × F) >> s)
divisor   = D >> s
screen    = trunc(numerator / divisor) >> 1
```

Right shifts round towards negative infinity. The divide truncates towards zero.
The existing zero-divisor handling and clipping rules are unchanged. Setup can
overflow the signed multiply in generated C. Even when that multiply fits, the
local term can push the sum across the sign boundary. A wider intermediate
followed by a narrowing cast alone would still lose the sign.

For example, at F = 1,919 and T = 1,119,671 with D = 2,242,926, two vertices
at −1,869 and +1,868 project to 478 and −478 under the old wrap model. After
one shift they project to 478 and 479. These are signed screen coordinates
before the viewport offset. In the negative example F = 3,839, T = −557,919,
v = −2,077 and D = 645,856, the old 1,660 becomes −1,664.

### Range and rounding

[projection_range.h](../src/projection_range.h) uses the magnitude m already
computed for the shifted translation. That unsigned value also represents
the magnitude of the most negative signed integer correctly. The predicate
keeps the original ceiling and reserves space for the worst local coordinate.

```text
m ≤ 6,500,000  and  (m + 32,768) × |F| ≤ 2,147,483,647
```

The widened unsigned product is safe even for the extreme input words. Taking
the magnitude of the raw focal word handles −32,768. Zero needs no special
division path. For nonzero F the second test is equivalent to comparing m with
`floor(INT32_MAX / |F|) − 32768`. The local product fits by itself, and shifting
it cannot increase its magnitude. The triangle inequality therefore bounds
the complete numerator as well as the signed translation product. Even at
|F| = 32,768 the permitted translation is 32,767, so 17 shifts suffice for
any signed 32-bit translation. No extra work occurs in the vertex loop.

For |F| at most 328 the old ceiling suffices. For larger scales a translation
can require another shift even when the actual vertices would have fitted.
This deliberately conservative choice avoids a per-model scan. It preserves
the original arithmetic wherever the shift count is unchanged. It can change
rounding elsewhere. For example T = 1,100,001, F = 1,919, v = 0 and D = 2,198,856
give 480 before and 479 after. One coordinate step can change several colour
levels at an edge. This repair does not promise a one-level pixel bound or
resolve unrelated depth, clip or final 16-bit coordinate limits.

### How the generated code uses the guard

[scripts/lift.sh](../scripts/lift.sh) runs the
[range pass](../scripts/integrate_projection_range.py) after camera integration
and checks it again after the native register handoffs. The pass changes only
the branch that exits each scale loop, plus one include per affected file.
The shift, counter, back edge, original comparison operands and carry
calculation stay in place. The helper takes its two values as arguments and
accesses no guest registers. Its [handoff](../evidence/lifted-native-handoffs.json)
therefore needs no register publication.

| Setup | X compare and copies | Y compare and copies | Generated units |
|---|---|---|---|
| Normal object, `487988` | `487ECF` × 17 | `487F14` × 18 | 86 |
| Single polygon and debris, `48E6C4` | `48EE69` × 10 | `48EEAE` × 11 | 89 and 90 |
| Alternate object, `48EF80` | `48F184` × 1 | `48F1C9` × 1 | 90 |

The X word at `53E05C` corresponds to the high half of the original packed
read at `53E05A`. Y uses `53E05E`. The translation products at `53DFD8` and
`53DFC8` and shifts at `53E064` and `53E060` still feed the ordinary, clipped
and reprojected paths at `4892CE`, `488A25` and within `48B9EC`. The
[resident city renderer](../src/render/resident_world_draw.c) reads the same
values. No renderer, camera, culling policy, save format or player option
changed.

The pass checks the supported original executable before writing. It pins
the containing functions and hashes each unmodified loop from its label
through the multiply, after undoing only the exact known predicate in memory.
All 59 copies must be present. The full pass also rejects unaccounted sites
in other units. It stages all three files, replaces each individually and
attempts rollback on a write error. A leftover `.projection-range.pending`
directory blocks reuse after an interruption. Regenerate in a fresh working
directory if this happens. Never delete the marker to force a build.
CMake checks the three units before building the player, including incremental
builds. [Checks and recovery](TESTING.md#object-projection) ·
[Validation scope](DEVELOPMENT.md#object-projection-20261215).

## Camera selection in the current player

Schema 2 uses `Camera.FOVDegrees` from 70 to 90 degrees, default 80. At 4:3
or wider [projection.c](../src/projection.c) uses a reference width of four
thirds of the gameplay height. It divides that width by twice the tangent
of half the angle and rounds to the nearest integer. The angle overrides
the old scale controls at startup. At 3840 × 2160 and 80 degrees the camera
input is 1,716. The object guard reads the final axis words independently.
The legacy Hor+ interface below and its earlier measurements remain useful
for old profiles and regression tests.

## Legacy Hor+ and baseline FOV

`src/projection.c` ports the prior mod's `mod/src/display/display.c`
`gp_adjust_focal()` calculation into native C. It changes the focal input to
the original camera constructor, so the original projection and visibility
frustum are built from the same value. It does not scale a finished frame,
stretch the viewport, change the depth test, or replace the camera math.

Call `gp_projection_configure(HorPlus, FOVScalePercent)` after snapshot memory
initialization and before original startup. Its default is disabled with scale
100. Invalid scales are rejected before either preference changes. The supported
range remains 75–150 and the scale applies only when HorPlus is enabled, matching
the previous mod. Changing this preference requires the next mission camera
initialization; an explicit numpad FOV choice remains independent.

For actual gameplay width `w`, height `h`, and original focal `f`, the adjusted
focal is rounded to the nearest integer:

```text
focal = f × (4h / 3w) × (100 / FOVScalePercent)
```

The calculation uses 64-bit intermediate values. Width must be 640–8192, height
480–8192, aspect ratio at least 4:3, and the result must be 1–16383. Unsupported
inputs retain the original focal exactly. With HorPlus disabled, even an unused
non-default scale leaves the original focal untouched. At 4:3 and scale 100,
enabled HorPlus also retains it exactly. Wider aspects retain the 4:3 vertical
view, within integer rounding, and show more of the scene horizontally. Larger
scales widen both axes.

| Actual original gameplay viewport | Original V_FAR focal | HorPlus, scale | Applied focal |
|---|---:|---:|---:|
| 640×480 | 460 | disabled, any valid scale | 460 |
| 640×480 | 460 | enabled, 100 | 460 |
| 640×480 | 460 | enabled, 125 | 368 |
| 3200×2000 fixture | 2300 | enabled, 100 | 1917 |
| 3200×2000 fixture | 2300 | enabled, 125 | 1533 |

The native helper reads the original gameplay dimensions at `531938/53193C`.
Requested presentation or window dimensions do not enter the calculation.
The direct OpenGL renderer supplies the configured gameplay viewport; the current
profile and observed original camera use 3200×2000 with focal 1917. The frontend
keeps its separate 640×480 logical layout and centred 4:3 presentation. The
selectable software reference renderer still uses 640×480 gameplay even with a
larger presentation window. Window size alone does not establish a larger game
viewport. These distinctions are measured in the original dimensions and camera
state, rather than inferred from the wrapper's former requested-display mode.

## Original source seam and interaction with other options

`scripts/integrate_projection.py` replaces only the original focal transfer at
`469F5B` (`EDX = EAX`) with `EDX = gp_projection_adjust_focal(EAX)`. The following
original arena argument and call to `492610` remain intact, including the
original callee's stack cleanup. The original camera stores its focal at
`541D28`; the following original call to `458E10` rebuilds the viewport and
projection matrix. Original ViewDepth presets still choose their original
width-dependent focal before this adjustment.

The native world option at `469F62` adjusts the separate range arguments. The
camera tools teardown after that call clears its host debug state. Neither
competes for this focal transfer. Numpad FOV writes its explicit focal and calls
the original `458E10` rebuild; it does not pass through the baseline adjustment
again. A subsequent mission initializes the configured baseline normally.

The integrator pins OEM executable SHA-256
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`
and validates the original focal transfer, arena argument and camera-call bytes.
It requires all six lifted copies, rejects partially edited owned integrations,
plans changes before writing, and is idempotent. `--check` validates without
changing generated files. Existing world and camera hooks are retained.

## Verification and remaining evidence

`tests/projection.c` checks original selection, exact 4:3 identity, all four
original ViewDepth focal multipliers over seven aspects and every scale from
75 to 150, rounding bounds, unsupported dimensions, zero and oversized results,
atomic configuration rejection, and the actual-viewport diagnostic adapter.
`tests/test_projection_integration.py` has five passing tests for read-only check
mode, idempotence, adjacent owner preservation, alias/header failures, partial
edits and executable rejection.

`tests/projection_original_calls.py` compiles 14 hash-pinned, unchanged original
lifted functions. The actual original `492610` camera constructor and
`458E10 → 48FC04 → 48F494/48FC3C` viewport/projection chain run in a private memory
fixture, including the original matrix normalization functions. Only the
display-capability callback and an unrelated arena allocation are fixture
substitutes; unexpected renderer setup paths abort. Ten camera setups and one
numpad override/rebuild pass, covering original byte-identical projection state,
scale 125, widescreen fixtures, return to original selection, original inclusive
viewport bounds, the focal-dependent matrix element, preserved registers and
original stack cleanup. The original inclusive right/bottom bounds are width−1
and height−1; the test preserves that behavior rather than substituting a new
viewport convention.

Those initial checks are source and original-call validations. Later native GPU
tests and private gameplay establish actual 3200×2000 rendering; see
NATIVE-RENDERER.md and the dated edge/performance reports. The diagnostics expose
actual viewport dimensions, the most recent
original and applied focal, setup/adjusted/unsupported counts, and configuration.
The stored applied focal describes the last baseline setup; it does not claim
to be the current focal after an explicit numpad override. A real gameplay
probe should also read `541D28`. The historical 640×480 scale-125 run below is
separate from the current 3200×2000 scale-100 native profile.

## Future Windows port

The calculation and original source-level seam are platform-independent. A
Windows backend should supply its actual gameplay viewport and call the same
configuration interface. It should not restore the old DLL hook, depend on
requested window size, or assume presentation size equals render resolution.
The original 4:3 path and explicit debug FOV precedence should remain selectable.

## Bounded live verification, 2026-11-01

With HorPlus=true and FOVScalePercent=125, the actual640×480 reference camera
changed its original focal460 to368 in Mission2. Diagnostics recorded five
adjusted setups and zero unsupported inputs; all post-start observations kept
focal368. The captured cockpit/world frame showed the wider field while the
normal keyboard fire and pause path remained usable. This does not establish
high-resolution widescreen rendering: the actual game viewport was still4:3.
See `evidence/keyboard-projection-stage3.json` for the private34-second run and
its source/configuration identity.

## Current GPU edge handling — 2026-11-02

The original camera, frustum and near-plane preparation remain in place. Native
projected polygon adapters retain offscreen XY instead of independently moving
corners onto viewport edges; the GPU clips geometry and interpolates attributes.
Projected 3D texture submissions explicitly use reciprocal-depth-correct UVs,
even when the original logical material requests affine interpolation. UI and
sprite material policy is preserved. This does not adjust FOV or object culling.
The bounded upstream projection trace did not justify modifying original
`48B9EC`. See `EDGE-RENDERING-20261102.md` for the source, pixel and runtime proof.
