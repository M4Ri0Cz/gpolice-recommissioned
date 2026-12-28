# GP2 Windows S2 native player

S2 starts from `d30625167d5309f95505ffec2c4493671fe5ffb5`. Independent I3 QA
accepted the campaign graph at that revision, and I4 accepted the common
Windows foundation with its scoped GP1 runtime results. The
[I3 handoff](WINDOWS-I3-F9D396E.md) retains the original compilation failures
and component evidence.

## Compile and link boundaries

Windows C++ campaign targets include a small platform header before their
own headers. It includes Win32 once and removes the obsolete `near` and
`far` macros so they cannot erase existing geometry and effects identifiers.
This leaves the native 71-unit archive and one-unit campaign entry intact.
Linux keeps its existing include and entry routes.

The Windows OpenGL import library supplies the original 1.1 export table.
The remaining texture-unit and separate-blend calls resolve inside the
current SDL OpenGL context through the existing S1 procedure binding.
The native graph explicitly links winpthread for the shared subtitle clock.
vcpkg stages its resolved package DLLs. The player link also stages
hash-pinned libc++, libunwind and winpthread from the selected LLVM/MinGW
x64 sysroot using the existing Windows runtime staging script.

## Unicode and user paths

The PE player uses the Unicode CRT entry point. It converts each wide
argument to owned UTF-8 bytes before passing the ordinary argument vector
to the campaign parser. SDL receives `SDL_SetMainReady` before any
initialization. Linux enters the same parser through its existing `main`.

Paths the parser reads become native filesystem paths. Asset lookups based
on SDL's executable directory decode that UTF-8 directory explicitly.
The icon loader passes UTF-8 to SDL, and filesystem paths used for the save
backup and recording sidecar stay native when their ASCII suffixes are
appended. Path names in diagnostics are encoded as UTF-8. Existing S1 config,
persistence, helper and crash-log ownership still apply.

## Reproduction and verification

`local/s2-evidence/build.ps1` prepares the I3 File API query, configures the
existing Windows presets against the installed pinned vcpkg tree and runs the
default `cmake --build build/gp2-windows-<config> --parallel 2` command.
`test.ps1` builds the registered campaign/configuration and platform
fixtures and runs CTest. The Unix/Windows test branches use their respective
host environment APIs. SDL controls use the dummy driver and virtual devices.

The Windows CLI fixture takes the real player and a synthetic save from the
production serializer. It copies the player and app-local DLLs into a private
Unicode path, limits PATH to System32, and exercises configuration checking
and writing, environment selection and save inspection without game media.
`check-pe.py` walks application-local imports recursively and records machine
type, hashes and Windows API-set/System32 boundaries. The scripts and outputs
are private development evidence.


Both default builds returned 0 and produced x64 `woj-native-mission.exe`
with the same 72-source campaign inventory. The executable hashes are:

| Build | SHA-256 |
| --- | --- |
| Debug | `2a9ebd243886ab3a5fc4e2ea6365ea5d2dd5dfc8dc9853cefe2268298e3bb0cc` |
| Release | `2a6b9a499f18a857be40eb4450eef35e3bafb128d75cf5df891c4788c9963bf2` |

Each PE has ten recursively resolved app-local DLLs. Three are the
compiler runtime files described above. Seven are the SDL2, FreeType,
zlib, PNG, bzip2 and Brotli dependencies staged for that configuration.
The remaining imports resolve to Windows System32 or API sets. The CLI
test launched the copied application with this local set in both
configurations and inspected the synthetic save through the actual
campaign command line. The damaged save was rejected, and inspection
left the valid save bytes unchanged.

The registered suite passed **21/21** in each configuration with zero
failures and skips. The first Windows controls run picked up host devices
in addition to SDL virtual ones. The registered fixture now disables
physical Windows joystick backends for its own process. All 156 original
controls assertions run. The display fixture resets its own default INI
at the path the production loader actually uses, so repeated runs can test
creation again. The test scripts also preserve the earlier failed logs.

The `gp1/` and `shared/` Git trees match the accepted parent exactly.
The existing Linux target paths are retained. Linux compilation and
execution, media imports, campaign play and installed payload
qualification remain separate. This is the S2 developer result for
independent QA.
