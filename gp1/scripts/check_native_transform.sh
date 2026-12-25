#!/bin/bash
# Rewrite 2 check (9 December 2026; docs/FRAMERATE-REWRITES.md#rewrite-2--native-model-transform).
# Compares the lifted model transform 4875B8 with the native one on random
# inputs and times both, on x86-64 and i686, with the release compiler flags.
# The lifted body is copied from the ignored lift (generated/recomp_0085.c)
# into .local/native-transform-check, which stays private.
#   scripts/check_native_transform.sh [CASES [SEED...]]   default 20000 cases, seeds 1 2
set -euo pipefail
G=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
R=$(dirname -- "$G")
OUT="$G/.local/native-transform-check"
RT="$G/third_party/pcrecomp/runtime"
CASES=${1:-20000}; shift || true
SEEDS=("${@:-1 2}"); [[ $# -eq 0 ]] && SEEDS=(1 2)
mkdir -p "$OUT"
LIFTED="$OUT/lifted_4875b8.c"
{
    echo '/* Copied by scripts/check_native_transform.sh from generated/recomp_0085.c. Private. */'
    echo '#define RECOMP_GENERATED_CODE'
    echo '#include "recomp_types.h"'
    echo 'int gp_model_oracle_enter(uint32_t entry, void (*body)(void));'
    echo '#ifdef RECOMP_LOCAL_REGS'
    echo '#define gp_model_oracle_enter(...) (RECOMP_REGS_OUT(), (gp_model_oracle_enter)(__VA_ARGS__))'
    echo '#endif'
    awk '/^void sub_004875B8\(void\) \{/{p=1} p{print} p&&/^}/{exit}' "$G/generated/recomp_0085.c"
} > "$LIFTED"
grep -q 'gp_model_oracle_enter(0x004875B8u' "$LIFTED" || { echo "sub_004875B8 not found in the lift" >&2; exit 1; }
I=(-I"$RT/recomp32" -I"$RT/win32hle")
build() {   # build ARCH CC FLAGS...
    local arch=$1 cc=$2; shift 2
    local extra=(); [[ $arch == 32 ]] && extra=(-DRECOMP_FLAT_MEMORY)
    "$cc" "$@" -Wno-overflow "${I[@]}" -DRECOMP_LOCAL_REGS "${extra[@]}" -c "$LIFTED" -o "$OUT/lifted$arch.o"
    "$cc" "$@" -Wall "${I[@]}" -c "$G/src/native_transform.c" -o "$OUT/native$arch.o"
    "$cc" "$@" -Wall -Wno-overflow "${I[@]}" -c "$G/tests/native_transform_harness.c" -o "$OUT/harness$arch.o"
    "$cc" "$@" "$OUT/harness$arch.o" "$OUT/lifted$arch.o" "$OUT/native$arch.o" -o "$OUT/harness$arch"
}
build 64 gcc -O3 -DNDEBUG -D_GNU_SOURCE
build 32 "$R/tools/cc32" -m32 -march=pentium-m -mtune=generic -mfpmath=sse -O3 -DNDEBUG -D_GNU_SOURCE
status=0
for arch in 64 32; do
    for seed in "${SEEDS[@]}"; do
        printf '%s seed %s: ' "$([[ $arch == 64 ]] && echo x86-64 || echo i686)" "$seed"
        "$OUT/harness$arch" check "$CASES" "$seed" 2>/dev/null || status=1
    done
    "$OUT/harness$arch" time
done
exit $status
