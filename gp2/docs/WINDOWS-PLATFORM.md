# Windows platform services — S1

The [Windows S2 guide](WINDOWS-S2.md) describes the native player that consumes these services.

The [I3 integration guide](WINDOWS-I3-F9D396E.md) records where the new upstream components use these services.

S1 extends independently accepted S0 `1345cdb` above Windows `ef2cd2e` /
upstream `1002ef5c`. The owner approved this stage only. It makes the confirmed
Windows OS boundaries explicit, while keeping title logic, formats and GPU
algorithms intact. **It does not provide a linked Windows GP2 executable,
working media import, campaign kit or gameplay acceptance.** S2 remains inactive.
The [S0 guide](WINDOWS.md) retains its original graph/input evidence.

## GP2-S1-QA-01 — diagnostic filename correction

Independent QA rejected the original S1 checkpoint `b374fd8` for a Unicode
consumer bug: launch_settings converted the already native config basename to
UTF-8, then implicitly constructed a Windows narrow path. A name such as
`nastavení-音.ini` could therefore produce a readable report under the wrong,
corrupted name. The wide backend itself was correct. The original 9/9 focused
passes below remain historical results; they did not cover this caller's basename.

The caller now uses `crash_log_path` from `crash_log.hpp`. It copies the native
filesystem::path and appends only the ASCII `.crash.log` suffix. The original
path's bytes/code units are never round-tripped through a narrow encoding, and
an empty config path still selects stderr-only diagnostics. The same operation
retains the POSIX filename meaning. No backend, format, profile, helper process,
renderer or native entry-point behavior is changed.

The existing gp2-s1-crash regression calls that exact production helper before
installing the actual backend. Its test-only wide entry point receives Unicode
arguments losslessly; this is not a production S2 entry-point change. In each
Debug/Release run, controlled exception `0xe0475032` is expected six times:
ASCII directory/basename, Unicode directory with ASCII basename, Unicode directory
and basename, missing parent, directory target, and built-in/empty config.
The parent test returns 0 only after checking precise native paths, the absence
of alternative filenames, unchanged synthetic configs, bounded reports matching
captured stderr, four latest breadcrumbs and both open-failure/empty-path fallback.
Each run uses its own uniquely named fixture and retains the evidence.

Developer delta checks passed 1/1 in Debug and 1/1 in Release; each includes the
six real child exceptions. The actual main.cpp object also compiled in both.
Logs record exact commands/arguments, expected and observed child exit codes;
private `gp2/.local/s1-qa01/` records hashes and file inventories. Other S1 checks
were not rerun without relevant changes. Original QA FAIL evidence is preserved,
and independent delta acceptance is pending. Actual Linux execution remains
unverified; no S2, full native link, game, new upstream or publication is included.

## Files, Unicode and profile ownership

The existing C/C++ [immutable mapper](../../shared/readonly_file.h) remains the
single mapping implementation used by GP1 audio/presentation and GP2 audio.
`gp::ReadonlyFile::open(filesystem::path)` converts a native C++ path to explicit
UTF-8 before the existing strict UTF-8/Win32 adapter. It refuses embedded NULs
and preserves an existing mapping when an open fails. No `wchar_t*` is passed to
a narrow API and no active-codepage conversion substitutes for UTF-8. Its C API
and POSIX mapping implementation are unchanged. The C++ Windows include also
undefines obsolete `near`/`far` memory-model macros, which otherwise erase the
existing geometry method `near` when headers are included in a different order.

GP2's `native/mission/platform/windows_host_file.hpp` owns Windows host file
transactions. Config and save writers call it only in their Windows branches;
their POSIX bodies, parser and serialization remain intact. A new exclusive
sibling name uses process ID and an atomic sequence, with CREATE_NEW collision
checking and a bounded retry count. Binary writes handle partial progress in
4 KiB chunks, flush the file, check close and publish with same-volume
MoveFileExW. Replacement uses MOVEFILE_REPLACE_EXISTING; first-run creation
omits that flag and loses cleanly to another creator. No copy-across-volume
fallback, shared temporary directory or truncation of the old target occurs.

Write, flush, close or publish failures remove only this transaction's sibling
and retain the old target. The test-only write/flush/publish probe is passed as
an explicit function pointer; production reads no fault-injection environment.
The existing config expected-content comparison still refuses a stale editor
snapshot before starting a transaction. It is not a new cross-process compare
and-swap lock. File flushing is not a claim of whole-volume or power-loss
metadata durability. This helper is for trusted native profile paths, not guest
filesystem emulation or a substitute for GP1's rooted/reparse-safe INI writer.

Windows config defaults are `%LOCALAPPDATA%/GPoliceWeaponsOfJustice/GPoliceWOJ.ini`,
with an absolute XDG_CONFIG_HOME taking precedence as `gpolice-woj/GPoliceWOJ.ini`.
WOJ_CONFIG still explicitly selects a file. Data/demos use absolute XDG_DATA_HOME
(`gpolice-woj/demos`) or LOCALAPPDATA (`GPoliceWeaponsOfJustice/demos`); saves stay
in the existing sibling saves directory. Windows environment paths are read with
GetEnvironmentVariableW. They do not enter GP1 profiles or silently fall back to
the current directory. These are process-local inputs, not system environment
changes. CLI/native argument forwarding uses explicit UTF-8 paths, and executable
identity comes from GetModuleFileNameW rather than `/proc/self/exe`. Final Windows
wide-entry-point/argv integration and end-to-end Unicode launch belong to S2.

## Helper process ownership and replies

`platform/windows_child.hpp` implements a synchronous supervisor with a serviced,
nonblocking stdout loop; the caller can keep SDL events/loading presentation
responsive. It requires an existing absolute Windows PE executable. GetBinaryTypeW
rejects bad/DOS/script images before launch. The command line is assembled from
an argument list with Windows quote/backslash rules and strict UTF-8 to UTF-16
conversion, including empty arguments. No shell, PATH search, global environment
change or command-string interpolation is used.

CreateProcessW receives an explicit application name, CREATE_NO_WINDOW and an
extended startup attribute list. Only stdin=NUL, the stdout pipe and a duplicate
of the parent's stderr (or NUL if absent) are inheritable. The read pipe and
unrelated handles are excluded. PROC_THREAD_ATTRIBUTE_JOB_LIST attaches the child
to an exclusively owned kill-on-close job before its first instruction can run.
This requires Windows 10 or later; GP1's platform minimum is not changed. A caller
whose enclosing job forbids the new job fails with a normal Win32 error; there
is no breakaway or weakened-ownership fallback. A scoped SetThreadErrorMode also
prevents loader/open-file error boxes in the calling thread, then restores its
previous mode. Launch errors remain reported as system errors.

Every loop iteration services the callback and reads at most 4 KiB. Reads are
bounded to 1 MiB total by default; the wait/I/O timeout defaults to 600,000
milliseconds after successful process creation. Synchronous OS launch validation
time is not included in that deadline.
A false/throwing service callback, timeout, malformed reply or output limit
terminates only the owned job and waits for its root. The job includes decoders
created by its helper. Root completion drains stdout and terminates any remaining
descendants, even on exit 0. Handles close through RAII. No process-name kill,
shared helper termination or unrelated project control is used.

`windows_platform.hpp` chooses absolute WOJ_PYTHON or the executable-adjacent
`runtime/python.exe`; missing/relative helpers produce explicit errors. Python
gets `-X utf8`. The existing mission stage/ready/error protocol retains its
meaning, adds CRLF handling and a 16 KiB per-line/pending limit, requires a
complete absolute ready path and propagates nonzero exits. Movie preparation
also has bounded output, single absolute-path validation and serviced waiting.
No original importer, PAL data preparation or Python `fcntl` port is implemented
here; the unit tests use a small private protocol fixture.

Main's Windows save preflight runs a child before leaving the current flight.
Route requests then unwind the current session, audio, workers and GL resources
before main supervises the next Python route; this avoids keeping the old flight
alive behind a new window. Intermediate movies retain and restore their parent
as before and use the same owned helper API. Actual launcher execution, repeated
route supervision over a whole campaign and final portable helper staging are
S3/S5 work, not validated native play. Python `play` still has its original POSIX
preparation dependencies. The Linux fork/spawn/exec paths remain in their branches.

## Crash diagnostics

Windows `crash_log_windows.inc` replaces the proc/ELF/sigaltstack compilation
path only on Windows. The public GP2 diagnostic API and Linux backend remain.
A private Unicode append log falls back to stderr if unavailable; a reparse leaf
is refused. Fixed storage records launch/window/graphics plus four bounded
activity breadcrumbs, publishing through lock-free atomics. An unhandled Win32
exception or SIGABRT writes a report bounded to 12 KiB, including exception code,
address, thread/process identity, bitness, operation and elapsed milliseconds.
The handler performs no GL calls or dynamic string allocation and guards recursive
reporting. Its use of Windows/CRT reporting is not a POSIX async-signal-safety
claim. Normal fatal exceptions use the same bounded report. Windows' ordinary
unhandled-exception disposition is retained after logging.

GP1's report represents guest x86 state and its own incident lifecycle. Replacing
it with GP2's native exception backend would require a wider acceptance scope,
so extraction is deliberately deferred. GP1's stronger rooted INI transaction and
C launcher similarly remain unchanged. The new GP2-only file/process backends
live under `gp2/native/mission/platform`, not as pretend shared consumers. The
immutable mapper and the following GL resolver have real consumers in both games.

## GL binding

The shared C [gl_proc.h](../../shared/gl_proc.h) is now used by GP1's two existing
native-renderer loading sites and GP2 graphics/frontend/CRT/HUD loading paths.
It returns no function without a current SDL context in the calling thread.
It stores no global dispatch cache, so context/thread changes cannot reuse its
old lookup result. Existing object-owned GP2 dispatch tables retain their lifetime.
GP1's context creation, function lists, tiers, renderer and queue logic are intact.
GPED_CORE keeps its pre-existing SDL procedure lookup, since that editor route
owns its context separately; it is not ported or newly validated in S1.

GP2's typed adapter resolves CRT/HUD extension calls through SDL instead of ELF
prototypes that Windows opengl32 does not export. The 36 extension names are in
`windows_gl.hpp`; OpenGL 1.1 remains a normal system import. Original tier checks
still apply. Required entry points are checked before allocating optional CRT or
phosphor resources, so missing Windows functions take the existing original/
compatibility fallback without a partially created object's destructor trying
to call a missing function. Absent instancing uses the existing non-instanced
path. No geometry, shader, effect intensity, projection or rendering algorithm
was replaced. Pack absence still uses existing presentation fallback.

S1 verifies dispatch contracts without a GPU. It does not establish correct GL
ownership during actual frames, context recreation, visual parity, performance
or graceful gameplay shutdown on a driver. Those require subsequent native
runtime stages; a symbol audit is not visual acceptance.

## Reproduction and developer results

Use the explicit compiler, dependency prefix and Python setup in [WINDOWS](WINDOWS.md).
Reuse mode keeps manifest auto-install OFF. Create project-local TEMP/TMP before
testing; the earlier missing temporary directory is preserved as a failed harness
run rather than attributed to GP1. Configure each GP2 Windows preset with explicit
VCPKG_INSTALLED_DIR and Python3_EXECUTABLE, then:

```powershell
$targets = 'gp2-s1-files','gp2-s1-child','gp2-s1-crash','gp2-s1-gl',
           'gp2-s1-gl-c','gp2-s1-mapping-c','gp2-s1-loading','gp2-s0-input-check'
cmake --build build/gp2-windows-debug --target $targets --parallel 2
cmake --build build/gp2-windows-release --target $targets --parallel 2
ctest --test-dir build/gp2-windows-debug -L 'gp2-s[01]' --output-on-failure
ctest --test-dir build/gp2-windows-release -L 'gp2-s[01]' --output-on-failure
```

CTest sets private scratch and the selected Python for these tests; S1 cases have
a 30-second harness timeout. Seven existing whole-native-library checks remain
registered but unbuilt/unrun. There are 16 enabled registrations, nine executed
in this stage, and no skipped S1 requirements. This does not constitute S2 test
closure. Developer results and full command/environment logs are private under
`gp2/.local/s1/`:

| Contract | Actual coverage |
| --- | --- |
| C++ files/config | Unicode immutable mapping, binary atomic replacement, exclusive temp collision, partial-write/flush/publish failure retention for old/new targets, readonly/directory/existing-destination refusal, actual config save/reload/stale-content rejection and separate Windows default profile |
| C mapper | Existing GP1 C test compiled separately for GP2: UTF-8, immutable mapping, failed-open preservation, close and handle lifetime |
| Helper | Unicode executable/arguments, spaces/quotes/trailing backslashes/empty strings, split stdout, exit 7, malformed/missing/relative executable and invalid UTF-8/NUL/long arguments, output limit, timeout, nested-child cancellation and successful-root descendant cleanup |
| Loading | Actual prepare_selection with split stage/ready, Unicode result, nonzero error, relative/truncated/oversize replies and throwing service cancellation |
| Crash | Real child unhandled Windows exception, bounded report and latest four breadcrumbs |
| GL C/C++ | Controlled C lookup contexts/replacement/missing function and real SDL no-current-context rejection/fallback gates; no context/window created |

Debug and Release each passed seven S1 checks plus two S0 checks, with zero final
failures/skips. Eleven touched production GP2 C++ units compiled separately in
each configuration; no native archive/player link was attempted. Known existing
warnings in ground_turret/effects headers were not suppressed. GP1's actual
renderer object compiled in both configurations, and immutable mapping,
config-store and settings/fonts passed 3/3 in each. Four generated S0 header
hashes still match across configurations. CRT/HUD COFF symbol inspection checks
that non-1.1 extension calls do not remain direct external GL symbols.

Historical development failures remain in the logs: missing Win10 attribute
compile selection, an incomplete standard header include, SDL main adaptation,
empty-argument conversion, legacy Windows near/far macro interference, and the
initial cold handle-count assertion. On this host the first process launch added
six persistent handles; all subsequent success/error/cancel cycles and twelve
repeated launches were stable. The owner of that one-time host initialization
increase was not independently identified, and it is not silently described as
zero cold growth. Owned nested processes were directly observed terminated.
The new malformed non-PE test also blocked at creation and was stopped by its
verified private test PID; executable preflight and scoped error mode then passed.
No GUI capture was taken, so a particular Windows dialog is not a proven cause.

Linux execution remains unverified: WSL is not installed on this host, and no
Linux environment was created. Original POSIX branches/build scripts remain;
Windows PASS is not transferred to Linux. No game, media/BIOS import, GPU, actual
audio device, VM, Computer Use, package, push or publication occurred. The accepted
GP1 worktrees, binaries, profiles and tools remain protected by before/after
manifests. Independent QA must review this source and evidence; developer PASS
does not substitute for it. Stop at S1; S2 needs separate owner approval.

## API references

The ownership design follows Microsoft's [process creation](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessw),
[restricted handle/job attributes](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-updateprocthreadattribute)
and [atomic job attachment](https://devblogs.microsoft.com/oldnewthing/20230209-00/?p=107812).
File commit uses documented [FlushFileBuffers](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers)
and [MoveFileExW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw)
contracts, without COPY_ALLOWED or a volume-wide flush.
