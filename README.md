# G-Police: Recommissioned for Windows

This unofficial Windows x64 port builds on
[CynicMimic's G-Police: Recommissioned](https://github.com/CynicMimic/gpolice-recommissioned)
and its Beta 3 development branch at f9d396e27ea86b8b411534c68730c1a9557199d8.
See [credits](CREDITS.md), [license](LICENSE.md) and the component notices.

This source tree covers G-Police, Weapons of Justice and the basic GPed Qt
editor. [Build from source](BUILDING.md) using the pinned local toolchain and
a separate build tree. That step verifies and supplies certain local build
inputs from an existing copy of the exact upstream Git repository. The
game media and imported data are separate. Use your own PC OEM v1.19.2
and European PAL SCES-01625 discs as applicable. Keep imports, snapshots,
profiles and projects local.

Windows GPed supports basic native Qt preview, standalone F5, Route Checker
and Stills import. The Custom Player reports stills=1 and preview=0. The
latter refers to advanced live preview, which the full upstream
--check-install also requires. Known upstream orbit issues remain.
See the [Windows build guide](BUILDING.md#windows-gp2-and-gped).

The Windows source update ships no Windows Setup or prebuilt executable.
Linux instructions remain in [GP1](gp1/BUILDING.md) and [GP2](gp2/README.md).
