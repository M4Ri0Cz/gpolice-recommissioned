#!/usr/bin/env bash
# Build the project artwork shared by both architectures. Keep existing packs.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
python3 -B scripts/prepare_hd_packs.py
menus=assets/menus/GPoliceMenus.bin
if [[ ! -e "$menus" ]]; then
    stage=$(mktemp -d assets/menus/.pack.XXXXXXXX)
    trap 'rm -f -- "$stage/GPoliceMenus.bin" && rmdir -- "$stage"' EXIT
    python3 scripts/build_menu_pack.py --output "$stage/GPoliceMenus.bin"
    mv -n -- "$stage/GPoliceMenus.bin" "$menus"
fi
if [[ ! -e assets/monitor/GPoliceMonitor.bin ]]; then
    python3 scripts/build_monitor_pack.py
fi
if [[ ! -e assets/monitor/GPoliceMonitor.motion ]]; then
    python3 scripts/build_headquarters_motion.py
fi
python3 tests/frontend_assets.py
python3 scripts/build_monitor_pack.py --check
