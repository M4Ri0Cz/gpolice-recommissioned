# Projection range correction for light streaks

**Historical Windows implementation.** This report describes the previously
accepted local repair. The current upstream-1002 candidate replaces its helper
and tests with the expanded upstream implementation; the commands and copy
counts below belong to that earlier checkpoint. Follow
[the current integration guide](WINDOWS-UPSTREAM1002.md) and upstream
[projection generation contract](BUILD-REPRODUCIBILITY.md) for a new lift.


This correction prevents screen-spanning faces caused by signed 32-bit overflow
in the original GP1 object projection. It retains the original geometry,
materials, clipping and power-of-two range reduction. It is not a z-fighting
fix or a replacement renderer. Windows technical and gameplay acceptance of
the combined implementation was reported by the project owner. The source
integration candidate still requires its own final review; Issue #1 remains
open. Linux runtime functionality has not been verified for this correction.

## Cause and production change

Object setup routines `48EF80` and `487988` reduce translation before multiplying
by the axis focal coefficient. The fixed 6,500,000 threshold did not reserve
room for that product and the subsequent signed-16 local-corner contribution.
For example, translation -557919 times coefficient 3839 fits at -2141851041,
but adding local X -2077 times 3839 produces -2149824644 and wraps positive at
`4892F4`. One corner projects to +1660 while its neighbours remain near -1655.
Another captured case already overflowed the setup multiplication at `487F01`.

`src/projection_range.h` supplies an inline arguments-only helper:

```
min(6500000, INT32_MAX / abs(axis_coefficient) - 32768)
```

Zero retains the original cap. Reserving 32768 covers the signed-16 local
vertex domain. The existing loop then performs any necessary extra halving;
its multiply, shift, divide, corner order, texture coordinates and submission
paths stay intact. The helper does not read guest memory, call guest code or
publish/change shared registers.

`scripts/integrate_projection_range.py` verifies the supported OEM EXE hash and
guards comparisons `48F184`, `48F1C9`, `487ECF` and `487F14`. The pinned lift has
1, 1, 17 and 18 copies respectively because entry aliases can begin within a
routine: **37 copies at four instruction addresses**. The integrator plans all
changes before writing, rejects missing/extra or unknown hooks and is
idempotent. `lift.sh` applies it before the native register handoffs. There are
now **159 registered handoffs**, including this arguments-only helper. Generate
C through the existing pipeline; never edit generated OEM C directly or commit
it to the repository.

## Focused reproduction tests

After the normal [Windows build preparation](../../BUILDING.md), run from the
repository root. Each configuration must already be configured as documented:

```powershell
cmake --build build/windows-debug --target windows-light-projection-range --parallel 1
ctest --test-dir build/windows-debug -R windows-light-projection --output-on-failure --parallel 1
cmake --build build/windows-release --target windows-light-projection-range --parallel 1
ctest --test-dir build/windows-release -R windows-light-projection --output-on-failure --parallel 1
& gp1/.venv/Scripts/python.exe gp1/tests/test_projection_range_integration.py --exe gp1/local/oem-disc/GPOLICE.EXE
& gp1/.venv/Scripts/python.exe gp1/tests/light_projection_original.py --exe gp1/local/oem-disc/GPOLICE.EXE
& gp1/.venv/Scripts/python.exe gp1/tests/test_light_streak_detector.py
& gp1/.venv/Scripts/python.exe gp1/scripts/integrate_projection_range.py --exe gp1/local/oem-disc/GPOLICE.EXE --check
& gp1/.venv/Scripts/python.exe gp1/scripts/generate_render_queue.py --check
```

Use the bootstrap Python environment with its pinned dependencies. The EXE is
an owned, verified import, not a downloadable test fixture. The C test includes
captured multiplication/addition failures and signed coefficient/corner/sign
boundaries. Six source-integration cases cover idempotence, wrong OEM, unknown
integration, extra copies and incomplete aliases. The Unicorn test executes
the supported original instruction sequences, including both setup paths;
`--followup-only` selects the two later 487988 cases. Six pixel-detector tests
exercise detection and rejection rather than assuming any thin shape is a bug.

## Optional image and draw replay tools

Normal builds use `GPOLICE_LIGHT_PROBE=OFF`; observer hooks and their storage
are compiled out. Developers can explicitly configure it ON, then supply an
existing private capture directory in `GP_LIGHT_PROBE_DIR`. The original
geometry-triggered probe remains available. `GP_LIGHT_IMAGE_SCAN=1` instead
selects completed RGB frames independently of geometry, and
`GP_LIGHT_FRAME_REPLAY=1` enables same-process GL command replay. Use copied
profiles, hidden owned windows and dummy audio for automated experiments.
The included mission 9 route is a bounded developer sample, not campaign
acceptance. All captures, dumps, logs, imported data and builds stay ignored.

The pixel scanner uses contrasting blue runs of at least 192 pixels outside
the lower fifth of the frame. It can miss other colours/widths and can flag
normal HUD, cockpit or exhaust edges. The CPU journal retains at most 16384
packets per frame; the GL journal owns at most 32 MiB with generated typed
payload relocation. At most 6000 game frames are scanned and eight captures
written, with a 120-frame cooldown. Resource mutation or an overflowing stream
rejects replay. Exact full-image baseline equality is required before draw
ablation. The range counterfactual validates captured source coordinates and
matches only those vertices in the owned command copy; it does not change live
gameplay draws. Saved packet/VBO files alone are not a portable GL-state dump.

Prior controlled Windows replay removed an actual 857-pixel streak by correcting
four source-validated coordinates, then restored the defective image byte for
byte when the old coordinates were restored. This causal control supports the
correction; absence of internal candidates alone does not. Captures/replays
stall the GPU and alter timing: do not use their apparent FPS as performance
or completed-GPU throughput evidence. No universal all-mission artifact-absence
claim or explanation of Beta 3's reported occurrence-rate change follows from
these tools. Other graphical limitations remain as listed in the public README.
