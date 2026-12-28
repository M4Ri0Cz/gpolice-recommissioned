#!/usr/bin/env bash
# Run after bootstrap and disc import. Rebuild from the project root.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
media=local/oem-disc
[[ -f "$media/GPOLICE.EXE" && -x .venv/bin/python ]] || { echo 'Run bootstrap and import the disc first. See BUILDING.md.' >&2; exit 1; }
bash scripts/prepare-presentation.sh
python3 scripts/demo_shape_ids.py "$media/RES.RDI"
.venv/bin/python scripts/dev_disc_inputs.py "$media"
.venv/bin/python scripts/prepare.py "$media/GPOLICE.EXE" local/original-v2.gpn
sh scripts/lift.sh "$media/GPOLICE.EXE"
python3 scripts/export_vehicle_shadows.py --source "$media" --output src/render/shadows/vehicle_sources.c --manifest evidence/vehicle-shadow-sources.json
python3 scripts/catalog_bloom.py --data "$media"
python3 scripts/catalog_bloom_gamma.py --data "$media"
python3 scripts/catalog_smoke.py --data "$media" --header src/render/smoke_catalog.h --evidence evidence/smoke-catalog.json
python3 scripts/catalog_cockpit_lit.py --data "$media" --output src/render/cockpit_lit_catalog.h --evidence evidence/cockpit-lit-catalog.json
python3 scripts/catalog_weapon_fx.py --data "$media"
python3 scripts/catalog_surfaces.py --data "$media"
sha256sum --check disc-tables.sha256
if [[ ! -d local/data-view-v2 ]]; then
    python3 scripts/asset_view.py "$media" local/data-view-v2
fi
