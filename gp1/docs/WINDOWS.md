# Windows source development

## Projection correction integration

The accepted projection repair guards both OEM object-setup paths through the
existing reproducible lift pipeline. The current handoff count is 159; the
original publication table's 158 below is retained historical evidence.
[Implementation and targeted tests](LIGHT-STREAKS.md). Project-owner-reported
Windows technical/gameplay acceptance applies to the approved implementation;
this publication candidate preserves its source bytes but is not a new binary
or campaign acceptance result. Linux runtime validation is not claimed.


This fork integrates GP1 from public upstream Beta 3
`084455cc868afd4263c7ea6ecf2c9ea7574f9d8b`. [Windows build instructions](../../BUILDING.md)
and [running/profiles](../../INSTALL.md) are the active Windows entry points.
The other feature manuals remain relevant, but Linux installers, GP2 and GPed
are not Windows deliverables. The license and complete original credits are
retained; no game data or optional presentation binaries accompany the sources.

## Runtime and source ownership

Windows is a 64-bit GNU/UCRT host for translated 32-bit guest code. The original
OEM EXE is an import/generation input, not a loaded native PE. The snapshot
binder validates its metadata and all 144 handlers before changing guest IATs.
The Windows pcrecomp patches preserve ABI, last-error and invalid-pointer checks.
File operations use checked root-relative handles and the private overlay rather
than passing guest paths directly to unrestricted host APIs. Guest environment
variables are isolated from the host. INI publication remains atomic and flushed.

Upstream Beta 3 owns the geometry optimizations and GL command queue. The game
thread prepares/copied commands; the render thread owns the GL context during
queue consumption. Readbacks/settings synchronize and acquire the context
exclusively. Receiver jobs copy their inputs and synchronize publication before
reuse. Windows normal ExitProcess drains/joins native workers before deleting
GL resources, because the OEM exit path otherwise bypasses atexit. A fatal
secondary-thread exit does not steal the GL context and leaves process teardown
to the OS; that does not constitute a graceful save. See
[render-thread ownership](RENDER-THREAD.md) and [resident geometry](GPU-RESIDENT-GEOMETRY.md).

Windows owner reads use the existing permission-checked VM read fallback; the
Linux owner-cache path remains conditional. No Windows pin-read optimization
is claimed. New native paths and worker/fence activity were recorded in the
preceding integration, including successful normal shutdown, rather than inferred
solely from their presence in the build.

## Build adapters and private outputs

`bootstrap_windows.py` creates only project-local Python/framework state and
the builder's contributor font faces. `prepare_windows.py` verifies owned media
and runs the existing import-derived generators and `lift.sh`; `GPOLICE_PYTHON`
selects Windows Python without changing the Linux default. All output remains
ignored. Patch replay reconstructs files from the pinned Git blobs; patch-file
CRLF and working-source CRLF are normalized separately, without relaxing source
content checks or overwriting unrecognized framework edits.

The public CMake presets select LLVM/vcpkg through process environment variables
and create a fresh build tree. They do not refer to an old workstation layout.
Optional original asset identity tests stay registered but explicitly disabled
without their exact packs; contributor-generated embedded fonts are not falsely
reported as matching the official atlas hash.

`play_windows.py` takes its own profile lock before initializing missing settings
or CFG and keeps it for the child process lifetime. Existing files are preserved.
First profiles select original sound and disable optional unbounded history and
diagnostic recording. The helper strips diagnostic environment overrides and
uses the native EXE and its local DLLs. It is an untimed source-build launcher,
not an installer. A direct uncoordinated native invocation does not participate
in the helper's profile lock. Back up profiles only after quitting.

## Validation and limits

The accepted integration's 50/50 Debug and 50/50 Release results, independent
technical QA and performance/user observations are summarized in the root README.
Those are historical integration evidence, not proof that every publication
adapter, generated font, binary rebuild or campaign mission is accepted.

Publication-specific checks exercise a new framework checkout and CRLF patch
replay, original generation, canonical table identities, a new Release source
build and focused Windows contracts. Four synthetic launcher tests verify default
profile initialization, existing bytes/save preservation, diagnostic-environment
removal and concurrent-lock refusal. The initial publication review reused an
explicitly selected compatible dependency installation; it did not yet validate
an online dependency bootstrap. The follow-up below closes that specific gap.
No gameplay or Computer Use is needed to
validate documentation/publication preparation. Exact final checks accompany
the maintainer's QA handoff rather than embedding private run logs in this tree.

| Publication check | Result and boundary |
| --- | --- |
| Fresh framework/Python and original generation | Passed; 37 patches across 33 files, 158 native handoffs; all six canonical table hashes match |
| Fresh Release production/test build | Passed with two compiler jobs; new source/font inputs, explicitly selected read-only dependency installation |
| Targeted native contracts | 8 passed, 0 failed/skipped: VM reads, file I/O, guest environment, config transaction, graphics/control menu input, native bootstrap and settings restart |
| Source launcher | 4 synthetic tests passed; actual native config inspection passed, no game launched |
| Optional exact presentation identity checks | 3 disabled: HQ motion absent, official embedded faces not supplied, legacy atlas absent; none counted as a pass |
| App-local DLL closure | Static import-table validation; not a new game/audio/driver acceptance claim |
| Other platforms and acceptance | No new Debug full suite, Linux runtime, gameplay or performance rerun for publication |

The first generation invocation lacked the documented compiler PATH and stopped
at the gamma-catalogue helper. With the compiler environment set, remaining
catalogues and all canonical hashes were checked without regenerating the same
translated C again. The checkout/CRLF bootstrap defects found during preparation
were corrected before the final replay; they are not counted as successful
initial attempts. These original results retain their original scope.

### Dependency-bootstrap follow-up — 12 December 2026

The documented baseline was cloned and bootstrapped in a new project-local vcpkg
directory. Download, registry, binary-cache and installation targets started
empty, with inherited binary feeds cleared. The log records **0 restored
packages** and all nine requested target/helper packages built and installed,
including SDL 2.32.10#1, SDL_ttf 2.24.0, FreeType 2.15.0 and Zlib 1.3.2#3 with
their dependencies. Debug and Release dependency variants were produced. No
private Beta 1 installation or cache supplied these packages. LLVM was freshly
extracted from the already SHA-verified official archive; its ZIP was not
downloaded again. All working/cache/temp paths were on the project data drive,
and only child-process environment settings were used, with two compiler jobs.

The actual Windows project preset configured successfully against that new
installation. A small dependency-only program compiled, linked and ran using
app-local fresh DLLs with PATH limited to System32: SDL/SDL_ttf runtime versions,
TTF_Init and Zlib compression passed without initializing SDL audio/video.
The actual graphics-menu input target also built against the new dependencies
and its one selected CPU contract passed (1 passed, 0 failed/skipped). This is
dependency/build evidence, not a new game, renderer or broad gameplay regression.

The first validation attempt stopped before package installation because its
isolated registry-cache environment variable named a directory not yet created.
Creating that empty directory allowed the clean installation to proceed; no
old dependency cache was substituted. BUILDING now explicitly creates the
registry/temp directories and clears inherited binary feeds. There was no
remaining network/external blocker. The three optional exact-asset tests above
remain disabled for the same stated reasons and are not counted as passes.

The maintainer's approved sequence is documented in
[CONTRIBUTING](../../CONTRIBUTING.md#maintainer-publication-sequence): after final
QA and owner approval, push windows; the owner then changes the default branch
and verifies the live README and all three issue forms. Those public actions
and live checks have not been performed by this source-preparation work.

Known depth artifacts, possible real-window render-ahead latency, the native
non-codepage path limitation and incomplete all-mission gameplay acceptance
remain open. No installer, GP2/GPed Windows port or new depth repair is included.
Linux build/runtime is not revalidated by Windows checks. Missing optional art
does not authorize substituting or redistributing somebody else's assets.
