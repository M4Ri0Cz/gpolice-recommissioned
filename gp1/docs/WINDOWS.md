# Windows source development

The private Unicode runtime uses `wmain`, host UTF-8 argument ownership and wide
Windows file adapters for installation paths. It has a new executable identity;
earlier accepted players are retained. The guest ABI/rooted file layer is
unchanged. [Implementation and checks](../../BUILDING.md).

An owner-authorized [private setup workflow](../../BUILDING.md) now wraps the
accepted campaign payload. It has separate tools/cache, versioned updates and
profile ownership; it does not change the renderer or publish an installer.

The local [I1–I2 integration](WINDOWS-UPSTREAM-F9D396E.md) advances the GP1
source to `f9d396e`. The [previous integration](WINDOWS-UPSTREAM1002.md)
records the accepted `1002ef5` checkpoint and its validation. [BUILDING](../../BUILDING.md) and [INSTALL](../../INSTALL.md)
are the source-build and private-profile entry points. Linux installers, GP2 and
GPed are not Windows deliverables. Earlier dated publication checks in the
development record retain their original scope.

Windows hosts translated 32-bit guest code with the 64-bit GNU/UCRT ABI. The OEM
EXE is a generation input, not a loaded native PE. The snapshot binder checks
metadata and all 144 handlers before changing guest IATs. Framework patches retain
ABI, last-error, invalid-pointer and root-relative file checks. Guest environment
and saves stay separate from the host and original media. INI updates are atomic
and flushed. Windows owner reads keep the checked VM fallback; no Windows pin-read
optimization is claimed.

The render thread owns OpenGL while consuming copied commands. Settings/readbacks
synchronize exclusive ownership; receiver jobs copy inputs before publication.
Normal guest exit drains and joins workers before GL deletion. Fatal secondary
thread teardown is not a successful save. See [queue ownership](RENDER-THREAD.md)
and [native geometry](GPU-RESIDENT-GEOMETRY.md).

`play_windows.py` locks a profile before initializing missing INI/CFG files and
throughout the child lifetime. It preserves existing files, strips diagnostic
overrides and has no gameplay timeout. New profiles use original sound and disable
optional recording. Direct native invocation does not participate in this lock.
Quit before backing up a whole profile. Private packaging/QA preserved the
original installation/profile; source publication does not distribute that kit.

Bootstrap uses project-local Python/framework state and contributor fonts.
Preparation verifies owned media and retains the Linux lift procedure. Presets
select LLVM/vcpkg from the process environment. The documented dependency baseline
was previously bootstrapped with empty targets/caches. Upstream-1002 acceptance
reused compatible dependencies and is not a second clean online bootstrap claim.
No private cache location is a prerequisite.

The accepted exact-asset configuration passed 67 tests per build type. Without
exact optional inputs, three identity cases remain explicitly disabled: HQ
motion, official embedded settings faces and the legacy graphics font atlas.
Contributor faces do not pass an official hash test. Disabled cases must be
reported separately. See [accepted validation](WINDOWS-UPSTREAM1002.md).

## Historical publication validation — December 2026

The following record belongs to the earlier source-publication checkpoint. Its
counts, generation contract and bootstrap results are historical; current
upstream-1002 validation is linked above.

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
