# Windows S3 — PAL import and native menu startup

S3 extends the independently accepted Windows S2 checkpoint
`68d66c1e6d1a5c850a596821af7cd91504be4d15`. It qualifies a private import
from an owned European Weapons of Justice disc and startup of the native
Win64 Release player into the main menu. The product of import is a local
cache beside the development workflow. Keep the original media read-only
and keep generated data outside source control.

## Tools and asset flow

Set `WOJ_PYTHON` to an absolute path to the private Python executable and
`WOJ_FFMPEG` to an absolute path to a private FFmpeg executable. The decoder
must support PlayStation STR and XA. Windows does not need a registered
Python or FFmpeg on PATH. The verification copied existing Python 3.13,
Pillow 12.3.0, NumPy 2.5.3 (cockpit authoring) and FFmpeg 9.0.2 into the
worktree. The PAL CUE points at the original track; a second CUE in a Unicode
folder may use the same track's absolute path. Set `WOJ_CUE` to that CUE and
`WOJ_MENU_CACHE`, `WOJ_MISSION_CACHE` and `WOJ_VIDEO_CACHE` to private cache
directories. Use a private `WOJ_CONFIG` for the startup check.

The launcher verifies the ISO volume, boot member boundaries and pinned PAL
boot identity. The Windows native route needs no console BIOS. The catalogue
produces the menu and links its shared generated font bundle. Missions import
geometry, scripts, presentation resources and original sound from the PAL
track. Briefing and video decoding use the same configured FFmpeg. Use the
stock audio index with no replacement entries to select original sound.
Prepare the four authored cockpit completion bundles from the PAL sources
with the existing cockpit tools. Havoc also uses the pinned first-game PC
input and its authored extension. The four completion files and output from
import are local data.

Windows uses the native campaign path and skips the POSIX-only editor revision,
alias and per-map overlay machinery. Use the standard console arguments on
the native route, including Unicode paths. The original Linux launcher and
POSIX locking path are retained. The change does not establish a new Linux
runtime baseline.

## Locks and process lifetime

Each importer takes an exclusive lock on its cache lock file. Windows locks one
byte and retries the expected contention errors until the holder exits the
scope. POSIX continues to use flock. A waiter rechecks the completed cache
after acquiring the lock. Import publication retains staging and atomic
replacement. Windows uses a hard link for the font bundle when available and
falls back to an atomically published copy. Warm reuse of the copy compares
its contents with the current bundle.

The native menu uses the S1 owned-child service to prepare its cache. A cancel
terminates the job and its decoder descendants. Forced termination can leave
an unpublished temporary directory in that private cache. The test recorded
one such directory and verified that no final movie was published. Keep test
scratch separate from production caches.

## Reproduction and developer results

Run from the root of a private checkout with the S2 Release build prerequisites.
For exact paths, exit codes, cache hashes and the automated checks, use the
private S3 evidence bundle. Its scripts stage the local tools, configure and
build the Release preset, prepare the stock inputs, import and exercise the
native player. The import commands are:

- `gp2/native/mission/mission_loading.py catalogue <menu-cache>/staging story 1`
- `gp2/native/mission/mission_loading.py world <ready-menu> story 1` and the
  same command for story 25.
- `gp2/native/mission/mission_loading.py briefing <ready-menu> story 1`
- `gp2/play --prepare-movie 10`

Run each using private Python with `-X utf8 -B` first on fresh isolated caches
and again on the same caches. Developer runs passed both times. Hashed warm
trees and timestamps stayed stable. The native player decoded the urban and
orbital world and script packages. The orbital world had 371 sky stars.
The original briefing decoded to 18,900 Hz, 16-bit mono PCM. PAL video 10
produced 230 frames at 320 by 208 pixels and 25 frames per second, with a
37,800 Hz stereo soundtrack. The generated font bundle and all four cockpit
completions were available. Two simultaneous cold world requests produced
one imported result. Invalid CUE, wrong boot, truncated extent, invalid
sound index and missing FFmpeg were rejected without replacing the snapshot
of completed data. Cancellation waited until the owned Python and FFmpeg
processes had exited.

The standard Release ALL build succeeded. The AMD64 player and its recursive
static PE imports have a separate manifest. The same player reached the root
menu in a hidden SDL/OpenGL window with private configuration/cache and dummy
audio. A Unicode trace file recorded root-menu frames. The check verified the
window was hidden, closed it with an owned window message, observed exit
code zero and verified the configuration was unchanged. No interactive
capture or mission startup was needed.

These are developer results for independent QA. The scope does not include
visual or audible acceptance, intro playback, imported mission gameplay,
the full campaign, Linux runtime, installer payload qualification or S4.
