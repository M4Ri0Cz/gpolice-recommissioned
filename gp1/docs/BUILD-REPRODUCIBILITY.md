# Source-clean build and handoff

The accepted Windows upstream-1002 integration and its validation scope are
[documented here](WINDOWS-UPSTREAM1002.md). Earlier Windows correction records
retain their named checkpoint; use the upstream helper contract for new lifts.


The [projection pass](../scripts/integrate_projection_range.py) runs as part
of [disc preparation](../BUILDING.md). It checks all 59 axis predicates.
An interrupted write leaves a `.projection-range.pending` directory that
blocks further use. Rebuild from a fresh source tree and empty generated
directory. Keep the marker in the interrupted copy. CMake verifies the
three affected units even on an incremental build.
[Verification commands](TESTING.md#object-projection).

The [benchmark clock](BENCH-DETERMINISM-20261209.md#deadline-safe-pacing) and its
two C fixtures include [bench_pace.inc](../src/bench_pace.inc). Keep it with
[bench_input.c](../src/bench_input.c) when rebuilding the player.
[Clock and runner tests](TESTING.md#bench-pace).

For this source distribution, see [building and testing from your own disc](../BUILDING.md). Historical results below describe their recorded checkpoints.

For the current Mint machine, follow the [destination-native rebuild](MINT-XFCE-20261107.md). It reuses the verified generated code and links against Mint libraries using the distribution’s SDL headers. The older source-clean experiments below retain their original toolchains.

## Control Setup callbacks — 8 November 2026

The generated game sources live outside Git. On a fresh lift, `scripts/lift.sh` runs `scripts/integrate_graphics_menu.py` to connect the controls editor and retain the original title drawing. If a local generated tree still has the earlier controls callback that skipped the title, run the integration script from the repository root with `--exe` pointing to the owned OEM v1.19.2 executable, then run `cmake --build build`. The script checks the executable hash and expected callback sites before writing. The integration test covers a clean input, migration of the previous hook, and a second application. [Checked sites (reference)](HISTORICAL-REFERENCES.md#ref-d7a03964715a) · [Verified build (public measurements)](measurements/control-setup-layout-20261108.json)

## World-haze integration — 2026-11-06

`scripts/lift.sh` now runs `integrate_native_haze.py` after native shadow
integration. It checks the original executable hash, one scene setup seam and
36 lifted horizon scopes and 35 polygon-centre rejection seams, preserving guest execution while suppressing original
horizon pixels only in the active replacement mode. Reapplication is idempotent;
`--check` reports pending edits without writing. The adapter is compiled into
the native executable and the shared GLSL is included directly by the renderer.
See [implementation and recovery](WORLD-HAZE-20261106.md). This change's
incremental build and source checks do not claim a new full source-clean rebuild.

The CRT addition includes a reproducible `pcrecomp-screen-transform.patch` for
the optional curved-menu input hook. Replay it in the existing sorted patch
stack. Readable GLSL is embedded by `scripts/build_crt_shaders.py` and checked
by its `--check` mode. `scripts/build_monitor_pack.py --check` verifies the
supplied source identities and exact RGB package; the package must be shipped
under `assets/monitor/` beside existing assets. The research ODT is development
reference only. See [CRT presentation](CRT-PRESENTATION.md) for runtime scope.

Stage 1 closeout requires a complete regeneration, compilation and component-test
run from the final source snapshot. An incremental build or successful patch
replay alone does not meet that requirement. `scripts/check_clean_build.py`
prepares and records that experiment without changing the working framework,
generated C, executable, saves, or original game installation.

The checker performs a **same-host source-clean build**. It copies the inspected
Python environment and uses archived SDL development packages, then records
their hashes and the compiler/system-library identities. It does not establish
a fresh-machine installation, a network bootstrap, or bit-identical binaries
across directories or toolchains. ELF files with debug symbols contain build paths; their
hashes identify the actual outputs but need not equal an existing binary.

The November 7 update moves preparation to `4719AF`, before recursive dome
rendering, migrates only the complete former `4719D0` hook and rejects duplicate
preparation. The source integration regression checks this ordering, migration,
idempotence and refusal before any writes. The 36 horizon and 35 polygon-cull
seams remain. See [the current haze guide](WORLD-HAZE-20261106.md).

## Issues the experiment controls

* `lift.sh` normally reuses `generated/`. Old split files can remain if a later
  translation emits fewer files. The clean fixture starts without that directory.
* `build.sh` normally reuses the CMake build tree. The fixture starts without
  cached configuration, objects or libraries and uses the unchanged build script.
  The Stage3 final recipe defaults to RelWithDebInfo; GP_BUILD_TYPE=Debug remains
  available for diagnostics. Build flags and identities are recorded per run.
* `bootstrap.sh` pins the framework commit and Python versions, while apt chooses
  SDL development versions from the current host repository. This checker
  reconstructs the SDK from the saved `.deb` files and records their exact hashes.
  It also verifies that those archives reproduce the SDK used by the live build.
* 9 December 2026: `patches/pcrecomp-owner-reads.patch` adds `hle_vm_read_owned`, `hle_machine_held` and `hle_vm_ranges` to `guest_mem.c`, `host_lite.c` and `win32hle.h`. It was made against the fully patched tree, including the scheduling patch, so `verify_patches.py` applies it after `pcrecomp-backedge-yield.patch`. [Implementation](FRAMERATE-REWRITES.md#rewrite-1--owner-reads-of-guest-memory).

* `verify_patches.py` compares the files touched by patches. The clean checker
  additionally compares the complete versioned and nonignored framework file
  inventory against a fresh pinned clone with the patches replayed. This catches
  an unrecorded edit to a different framework file. Git's executable bit is
  compared; differences in group-write permissions are irrelevant to source identity.
* The source copy includes uncommitted source files. A file manifest, Git commit
  and working-state report identify what was actually tested. A commit name alone
  would not identify a modified working tree.
* Accepted generated C is compared with the newly generated C. Missing callback
  bodies, stale aliases, unrecorded direct edits or changed integration output
  therefore fail the final comparison instead of silently becoming accepted.

These are controlled experiment boundaries. This audit has not established that
every possible unsupported instruction, indirect target or mission path is covered.

## Commands

The output must be a new directory below this checkout's `local/`. Existing
directories are refused and retained; the checker does not clean or overwrite
previous experiments. The original executable is read-only and must match OEM
v1.19.2 SHA-256 `7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.

Read-only prerequisite and identity plan:

```sh
python3 scripts/check_clean_build.py \
  --exe /path/to/original/gpolice.exe --output local/clean-build-plan
```

Validate source freezing, copied tool isolation, clean framework cloning, patch
replay/idempotency, full framework comparison and SDK reconstruction. This does
not start generation, compilation, tests or the game:

```sh
python3 scripts/check_clean_build.py --prepare-only \
  --exe /path/to/original/gpolice.exe --output local/clean-build-setup
```

After the combat repair and crash reporter are finalized and the reference
`generated/` tree has been regenerated, freeze source edits and run:

```sh
python3 scripts/check_clean_build.py --execute --jobs 2 \
  --exe /path/to/original/gpolice.exe --output local/clean-build-final
```

This creates a separate project, clones the pinned framework from local Git
objects without shared object hardlinks, and replays the portable patch stack.
The second patch application must change zero files. It uses fresh generation
and build directories, runs `lift.sh`, prepares the corrected snapshot, and runs
`build.sh`, including its CTest pass. Tests use dummy video/audio backends; the
game is never launched. No online download or package installation is performed.
Interrupts and timeouts terminate only the current owned subprocess group.

Build inputs copied automatically are `src/`, `scripts/`, `tests/`, `config/`,
`patches/`, `assets/`, `CMakeLists.txt`, `requirements.txt`, the framework pin, and the renderer
operand manifest. The top-level `shared/` folder, which holds SMAA and the other
code both games use, is frozen and copied beside the fixture's `project/`, where
the build looks for `../shared` *(17 December 2026; before then the list named
`third_party/smaa/`)*. A newly introduced build-time manifest outside these locations
must be supplied with `--extra-input relative/path`. All included scripts are
copied, including callback recovery and crash-reporting integration when present.

The read-only plan does not write a result file. Preparation writes
`preparation_verified: true` only after setup succeeds and deliberately leaves
`passed: false`. Only a completed `--execute` run can report `passed: true`.
The preparation check on this host is recorded in
`local/clean-build-setup-check-v3/result.json`: clean clone, repeat patch replay,
full framework comparison, copied Python isolation and SDK reconstruction passed.
This remains setup evidence; the complete experiment is recorded below.

## Completed frozen-source experiment

The shareable [clean-build summary (reference)](HISTORICAL-REFERENCES.md#ref-f6dabd5b5e2b) records
the input/output identities, stage results, passing tests and scope limits without
including proprietary assets or original-derived generated code.

`local/clean-build-combat-final/result.json` records a passing complete experiment
on 2026-11-01. It used two compiler jobs and took 908.96 seconds: 632.33 seconds
for regeneration and 268.59 seconds for the fresh build and CTests. The experiment
started from a new pinned framework clone and empty generation/build directories.

* All **178 generated files matched exactly**, including the six recovered OEM
  callbacks and the resulting **8,743 dispatch entries**.
* Renderer integration reproduced 116 sites and 605 generated copies. Control
  integration reproduced all 19 sites. The movie hooks also passed their guards.
* The corrected prepared snapshot reproduced its expected hash.
* The full fresh native build succeeded and **18/18 CTests passed**, including
  imported controls, strafe, audio notifications and crash reporting.
* Source and framework manifests showed **zero drift** in the live checkout and
  in the private fixture. The reference generated files also stayed unchanged.

The frozen source input manifest is
`8ee11f87befe8a8ebe498e8844232fc0386f7f7cab2770c37415baf2351c2700`.
It identifies the actual working files, including the repairs not yet represented
by the recorded base commit `7cf5594297edb109a2e3e2a93c112eb5d8f13e50`.
The clean executable is 208,389,984 bytes, SHA-256
`a954b9571b9038dd82498c34b8e563838757fe4177efd05103f5ca3863fd9d05`.
The accepted root executable was independently recorded at experiment start as
`c17bff62884e3097636f5a98ca45c68df96099fe8d1698d9b830efe269cb935a`.
Distinct Debug build directories are retained; no bit-identical ELF claim is made.
`reference-build-settings.json` also confirms that the native executable and HLE
library used the same compile/link settings after normalizing the project paths.

This closes Stage 1's source-clean regeneration/build criterion for this frozen
repair snapshot. It is not a combat or mission-completion result. The checker
did not launch the game; those native gameplay results must be assessed separately.

## Evidence and acceptance criteria

Every attempted setup/build retains `result.json` and stage logs. The result
records success, failure or interruption; elapsed times; exact command arguments;
framework pin; source commit/status; compiler/Python/package identities; and the
SDK archive hashes. Detailed source, Python, framework and SDK input manifests
are retained alongside it. Full execution also retains generated/build manifests,
the original CTest log and test-name inventory, generated integration evidence,
prepared snapshot hash, native ELF hash and linked-library hashes.

The corrected snapshot must reproduce SHA-256
`26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64`.
Neither the snapshot nor original-derived generated C belongs in a public source
handoff. Keep them in the ignored private experiment directory.

Stage 1's clean-build criterion can be closed only when the final experiment has:

1. A pinned pristine framework clone whose fully patched source matches the live
   accepted framework, including any added source files.
2. A fresh translation with all required integrations and no generated-file
   difference from the accepted reference tree.
3. Successful corrected snapshot preparation, full native build and all registered
   CTests, with a nonempty test inventory and the actual output identities retained.
4. No changed source/framework inputs during the experiment and no changed
   reference generated files while comparison was in progress.
5. A handoff tying that source manifest to the accepted native gameplay build and
   preserving the remaining gameplay limitations. Build success itself does not
   establish combat, mission completion, campaign persistence or audio fidelity.

The setup checker also has a small independent boundary test:

```sh
python3 scripts/check_clean_build.py --self-test
```

This validates manifest change/addition/removal detection and refusal of existing
or escaping output paths. It does not count as a full clean-build experiment.


## Stage 3 development reproduction

The frozen development checkpoint passed a new isolated clean experiment in
`local/stage3/clean-build-native/result.json`. All240 source/build inputs were
recorded, all178 regenerated files matched, and the prepared snapshot retained
the expected hash. The fresh build passed47CTest checks. Both live and isolated
source/framework trees stayed unchanged throughout the 327.66-second
experiment. Framework/SDK comparison and repeated patch application also passed.

The working executable is identified by SHA256
`7ed55d5ec7763608357246309a78782b6961d20d0b96675fa802a1aad3b5ffd8`. The independent clean executable is
`8fd1be7ca5c635bdfe87110ceef779664ed9d3431c21256cd918692ef08ccd00`; differing Debug build paths are expected.
The compact identities and test inventory are in
[clean-build-stage3.json (reference)](HISTORICAL-REFERENCES.md#ref-e7cdcdede12e). This proves
reproducibility of this development source checkpoint, not complete Stage3
rendering or campaign compatibility. The Stage1/2 experiment above remains
preserved as the accepted historical baseline.

## Final Stage 3 accepted clean build — 2026-11-02

Final source `171930270755d61081c63b440a60f6a0d19cd25f` passed isolated run
`local/stage3/clean-build-stage3-final-05/`. The fresh pinned framework checkout,
twice-applied patches, frozen Python/SDK inputs, empty generated directory and
empty build directory reproduced all178 generated files exactly. The snapshot
SHA-256 is `26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64`.
All source/framework/generated drift arrays are empty. Elapsed time924.416s.

All targets built. CTest registered85 tests:82 passed,3 GPU tests skipped under
SDL dummy,0 failed. The actual host suite separately passed85/85 without skips,
plus14 hidden Intel GPU fixtures at exact2× MSAA. Neither test count substitutes
for the bounded gameplay evidence in STAGE3-ACCEPTANCE.md.

Independent clean executable SHA-256:
`1395e0809389cc4524c5f12d1afeac24518e1ed3a843b4e1f526ef6e2707b543`.
Installed/tested executable SHA-256:
`182e31e1ad7a192aefd1904bab17e71370e7ef79cbbf1faf95ddd474cb22cff3`.
Different build-directory executable bytes are not represented as bit-identical.
This establishes same-host source-clean reproduction, not hermetic inputs or
fresh-machine installation. The earlier47-test experiment above is historical.

[Final clean evidence (reference)](HISTORICAL-REFERENCES.md#ref-6baebeb87033) records tool,
input and output identities and hashes the full retained private result. The
ordinary launcher tested the installed binary/config through native flight,
menu return and normal Quit, then config activation passed its check mode.

## Restored native developer screens

The `lift.sh` developer-screen integration pass runs `integrate_debug_tools.py` against the
supported original executable hash. It verifies every expected source marker
and alias before writing generated C, then emits
`evidence/debug-tools-integration.json`. Preserve this pass when regenerating:
hand edits to ignored generated files do not reproduce the weapons editor or
level chooser. The native adapters and tests are described in
[DEBUG-TOOLS.md](DEBUG-TOOLS.md).

The subsequent `integrate_demo_tools.py` pass installs the current streaming demo
adapter at checked input, clock, simulation, mission-entry and teardown seams.
It validates the supported original executable and expected generated aliases
before writing; the emitted `evidence/demo-tools-integration.json` records the
current inventory (607 generated seam copies for revision 5). Keep this pass after controls, camera and debug tools, and
before time-stop, in `scripts/lift.sh`. It relies on the controls entry's saved
output pointer; the integration regression checks that reapplying passes does not
duplicate that declaration. Exact source/header checks and idempotence must remain
part of regeneration, including the common teardown hook that saves an active
recording before mission state is destroyed.

Compile `src/demo_tools.c` and `src/demo_bar.c` with the existing debug UI and
camera adapters. Generated aliases alone do not implement recording, playback or
the bar. Version 2 journals ordinary mission input to a private temporary file,
streams complete 288-byte records into uniquely published clips and uses a
256-byte explicitly little-endian header with layout revision 5 at offset 28.
Ordinary action/scan/animation records include semantic and eye-camera state plus the
recorded views: offset 188 before the action callback and offset 184 before
simulation. Each also has a complete nine-word configuration block, at offsets
192 and 228 respectively. Preserve all 32 bits of each word, including fixed-point
fields `0x531224` and `0x531228`. Preserve both installation points, the post-action
`gp_demo_tools_simulation_begin` capture, and subsequent spectator camera/view
configuration restoration. Installing only the view while restoring old spectator
configuration loses original opening-camera evolution. Type-2 records contain visibility-query sequences for the following
action/scan/animation record. Their 248-byte payload holds one-byte site/result tokens,
with a bound of 65,536 queries per step. Keep all 54 original read-site IDs fixed:
the prior 51 address-sorted sites retain their numbers, followed by appended
`0x401f5a`, `0x40209a` and `0x402db6`. Site numbering is part of the format.
Preserve the scope around action/simulation, scan and animation callbacks. The rejected spatial-bitmap helper
is no longer a build dependency. Preserve the revision check: earlier private version-2 layouts
must be rejected, while published version-1 recordings remain readable.
Type-3 records journal the original outer-frame `0x402038` animation tick, including
expiry callbacks. Its live call is suppressed during version-2 playback; replay
dispatches recorded ticks in file order, including seeks, and pauses freeze them.
Do not replace this with one tick per displayed playback frame: traffic AI reads
the car orientations that animation changes. Each action/event/query chunk costs
288 bytes; actual storage depends on their combined rates and required preceding
history. The validated revision-5 sample used 9,956,992 bytes for 106.699 seconds
of mission history (a 91.012-second clip plus preroll), not a fixed storage rate.
Its timeline/counts and checked file
offsets are 64-bit; the host's seek/tell/truncate implementation must support
those offsets. Preserve version-1 reading and the separately bounded shipped
attract-resource path. Do not reintroduce the first restoration's 80-second or
131,072-step limits when regenerating.

Reproducibility checks include the demo file/lifecycle, visibility-query sequences,
semantic-camera/view ownership, both full configuration blocks and callback
view/configuration-overwrite handling, exact animation/expiry ordering and
suppression of live playback ticks, failed-action
retry prevention and mission-rebuild recovery, transport input and
source-integration targets, followed by private gameplay validation for capture,
mission cleanup, playback and seeking. A matching build or component fixture
does not establish identical complete-world replay. See
[DEMO-TOOLS.md](DEMO-TOOLS.md) and [TESTING.md](TESTING.md) for current ownership,
validation and the preserved prechange executable. The earlier campaign/demo
report documents the first restart-based version and remains historical evidence.


The subsequent `integrate_timestop.py` pass guards five OEM sites (40 generated
copies): four ordinary simulation/event calls and the 36 aliases of the main
loop's clock-resume call. Keep it after the camera and demo passes. It validates
all site counts before writes, preserves generated flags when a call is skipped,
and is tested for idempotence and missing-site/header refusal. See
[Camera tools](CAMERA-TOOLS.md#time-stop) and
[timestop-integration.json (reference)](HISTORICAL-REFERENCES.md#ref-57a86b23e41d). The 2026-11-03
time-stop check rebuilt the current generated tree and passed all 103 CTests;
it did not perform a new clean-room lift/build acceptance run.

## Cockpit completion integration — 2026-11-03

The normal lift runs `integrate_cockpit_extension.py` after shadow integration.
It pins the original executable SHA, validates the complete set of seams in
`recomp_0047.c` and `recomp_0090.c` before writing, and supports a read-only
`--check`. The authored ten-face data is generated by `build_cockpit_data.py`;
its `--check` detects stale compiled arrays. CMake links `cockpit_extension.c`
into the normal target. See [the feature guide](COCKPIT-COMPLETION.md) for the
complete-view selection, glass gate, split draw order and default behavior.

## Audio rate integration — 2026-11-03

**Superseded on 2026-11-04:** the 44,100 Hz effects extension and its test
were removed. This section records the previous build; see [current audio
settings](AUDIO-SETTINGS.md).

`integrate_audio_settings.py` is the final sound integration pass in `lift.sh`.
It validates 15 OEM seams and all generated copies, including the sample-rate
reader and both writers. See [audio implementation and checks](AUDIO-SETTINGS.md).

## Reconstructed menu fonts — 2026-11-04

The optional GPoliceMenuFonts.bin pack supplies high-resolution lettering while retaining original logical texture coordinates. See [font rendering, build commands, ownership and validation](FONT-RECONSTRUCTIONS.md). The focused menu-fonts-pack test accompanies existing texture, bitmap-text and CRT tests; private menu captures are recorded in the linked evidence.

## Audio rollback and briefing rotation — 2026-11-04

The lift no longer includes the removed 44,100 Hz effects extension.
`integrate_loadout_spin.py` now guards both the loadout angle at `0x00427890`
and the briefing angle at `0x00427AAE`; both use elapsed time with independent
clock state. The 113-test result, focused sanitizers, original-audio waveform
comparison and private Mission 1 scope are documented in
[audio settings](AUDIO-SETTINGS.md), [preview rotation](LOADOUT-SPIN.md) and
[dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-8ed2a876dc77). The monotonic clock
wrapper is validated on Linux; future Windows integration remains untested.

## Reviewed phosphor HUD — 2026-11-04

The [HUD guide](HUD-PHOSPHOR.md) describes the approved 49-texture pack, source identity checks, padded UV mapping, cropped font cells, scoped dynamic reticle/bar shader, focused validation and recovery. `scripts/build_hud_art.py` builds the portable derived art pack; `scripts/integrate_hud_phosphor.py` adds the two hash-guarded original caller scopes during source lifting. Original data, cockpit assets and existing settings retain ownership.
