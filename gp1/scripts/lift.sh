#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
exe=$(realpath "$1")
python=${GPOLICE_PYTHON:-"$root/.venv/bin/python"}
"$python" - "$exe" <<'VERIFY'
import hashlib, pathlib, sys
if hashlib.sha256(pathlib.Path(sys.argv[1]).read_bytes()).hexdigest() != '7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25':
    raise SystemExit('Unsupported original executable hash; expected OEM v1.19.2')
VERIFY
mkdir -p "$root/generated" "$root/evidence"
cd "$root/third_party/pcrecomp"
"$python" -u -m tools "$exe" --all --split 50 --output "$root/generated" --functions-json "$root/evidence/functions.json" --pe-json "$root/evidence/pe-analysis.json"
"$python" "$root/scripts/integrate_callbacks.py" --exe "$exe"
"$python" "$root/scripts/strictify.py"
"$python" "$root/scripts/integrate_native.py"
"$python" "$root/scripts/integrate_renderer.py" --exe "$exe" --report "$root/evidence/renderer-integration.json"
"$python" "$root/scripts/integrate_controls.py" --exe "$exe"
"$python" "$root/scripts/integrate_input_lifetime.py" "$exe" "$root/generated"
"$python" "$root/scripts/integrate_movie_close.py" "$exe" "$root/generated"
"$python" "$root/scripts/integrate_music.py" --exe "$exe" --report "$root/evidence/music-integration.json"
"$python" "$root/scripts/integrate_camera_tools.py" --exe "$exe"
"$python" "$root/scripts/integrate_keyboard_config.py" --exe "$exe"
"$python" "$root/scripts/integrate_world_options.py" --exe "$exe" --report "$root/evidence/world-options-integration.json"
"$python" "$root/scripts/integrate_mouse_menu.py" --exe "$exe"
"$python" "$root/scripts/integrate_projection.py" --exe "$exe" --report "$root/evidence/projection-integration.json"
"$python" "$root/scripts/integrate_projection_range.py" --exe "$exe"
"$python" "$root/scripts/integrate_native_render.py" --exe "$exe" --report "$root/evidence/native-render-integration.json"
"$python" "$root/scripts/integrate_native_shadows.py" --exe "$exe"
"$python" "$root/scripts/integrate_native_haze.py" --exe "$exe"
"$python" "$root/scripts/integrate_cockpit_extension.py" --exe "$exe"
"$python" "$root/scripts/integrate_presentation.py" --exe "$exe" --report "$root/evidence/presentation-integration.json"
"$python" "$root/scripts/integrate_loadout_spin.py" --exe "$exe"
"$python" "$root/scripts/integrate_resource_overrides.py" --exe "$exe"
"$python" "$root/scripts/integrate_audio_remaster.py" "$root/generated"
"$python" "$root/scripts/integrate_scanner_menu.py" "$root/generated"
"$python" "$root/scripts/integrate_debug_tools.py" --exe "$exe"
"$python" "$root/scripts/integrate_graphics_menu.py" --exe "$exe"
"$python" "$root/scripts/integrate_demo_tools.py" --exe "$exe"
"$python" "$root/scripts/integrate_timestop.py" --exe "$exe"
"$python" "$root/scripts/integrate_ship_collisions.py" --exe "$exe"
"$python" "$root/scripts/integrate_hud_phosphor.py" --exe "$exe"
"$python" "$root/scripts/integrate_gameplay_menu.py" "$root/generated"
"$python" "$root/scripts/integrate_model_oracle.py"
"$python" "$root/scripts/integrate_resident_world.py"
"$python" "$root/scripts/integrate_register_handoffs.py"
"$python" "$root/scripts/integrate_projection_range.py" --verify
