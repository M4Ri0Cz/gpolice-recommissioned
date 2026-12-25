# Windows source changes

## Upstream Beta 3 update — 1002ef5

Integrated upstream `1002ef5c8358039c971f25a1e55968a027fb2d84`, retaining Windows
and upstream history. GP1 builds from `gp1/` and `shared/` with C++17, updated native
weapon effects, surface marks and presentation availability checks. Windows
shared-file/presentation adapters and verified app-local C++ runtime staging
preserve the Windows build and profile protections.

Upstream projection guards (GP1-008), texture-name reservations (GP1-010) and
deadline-safe pacing (GP1-011) replace earlier local variants. Guest ABI, file
roots/overlay, isolated environment, atomic INI updates, saves and owned
worker/OpenGL shutdown remain.

Independent Debug/Release regression passed 67/67 per configuration with retained
exact assets. All 35 mission entries and four standard-timing routes passed;
Mario confirmed manual acceptance. Matched 1080p/4K checks found no significant
regression. This is not full campaign completion or broad hardware coverage.
[Evidence, settings and GP1-010 limits](gp1/docs/WINDOWS-UPSTREAM1002.md).

No public installer, GP2/GPed Windows port, depth-artifact repair or binary release
is included. Media, OEM-derived generated code, profiles and private diagnostics
remain excluded. Earlier release/acceptance records retain their identities.
