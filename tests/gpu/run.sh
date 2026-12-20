#!/bin/bash
# The real Mesa Intel driver on our kernel core (rig.cpp). No graphics hardware is used, so the pictures are wrong on purpose.
set -u; cd "$(dirname "$0")/../.."; O=$(realpath -m "${1:-build/gpu-rig}"); mkdir -p "$O"
W=(-std=c++20 -g -O1 -Wall -Wextra -Wno-unused-function -Ibuild/mesa/src/include)
clang++ "${W[@]}" -fsanitize=address,undefined -fno-sanitize-recover=undefined -o "$O/core-check" tests/gpu/core_check.cpp -ldl & a=$!
clang++ "${W[@]}" -shared -fPIC -o "$O/rig.so" tests/gpu/rig.cpp -ldl & b=$!
clang -O2 -Wall -Wextra -Ibuild/mesa/src/include -o "$O/gpu-check" gpucheck/gpu_check.c -ldl & c=$!
clang++ "${W[@]}" -fsanitize=address,undefined -fno-sanitize-recover=undefined -o "$O/engine-check" tests/gpu/engine_check.cpp & d=$!
S=(-O1 -g -Wall -Wextra -fPIC -Itests/gpu/fake -Ibuild/mesa/src/include -Imesa/blade)
{ clang -D_GNU_SOURCE "${S[@]}" -include sys/sysmacros.h -include mesa/blade/bladedrm_compat.h -c -o "$O/bladedrm.o" mesa/blade/bladedrm.c &&
  clang++ "${W[@]}" -DRIG_SHIM -shared -fPIC -o "$O/rig-shim.so" tests/gpu/rig.cpp "$O/bladedrm.o" -ldl; } & e=$!
clang++ "${W[@]}" -o "$O/shim-check" tests/gpu/shim_check.cpp & f=$!
sed -n '/^struct anv_state_table_cleanup {/,/^anv_free_list_push(/p' build/mesa/src/src/intel/vulkan/anv_allocator.c | sed -e '$d' | sed -e '$d' > "$O/table_part.inc"
clang -std=gnu23 -g -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=undefined -DBLADE_TEST_STATE_TABLE -I"$O" -Ibuild/mesa/src/include -o "$O/state-table-check" tests/gpu/state_table_check.c & g=$!
wait $g && wait $f && wait $e && wait $a && wait $b && wait $c && wait $d || exit 1
"$O/engine-check" || exit 1
"$O/state-table-check" || exit 1
"$O/core-check" 2>"$O/core.txt" || { tail -20 "$O/core.txt"; exit 1; }
LD_PRELOAD=$O/rig-shim.so timeout 60 "$O/shim-check" 2> "$O/shim.txt" || { tail "$O/shim.txt"; exit 1; }
grep -E '^rig: .* 0 mappings left, 0 wrong unmaps$' "$O/shim.txt" || { tail "$O/shim.txt"; exit 1; }
for rig in rig rig-shim; do     # straight into the core, then the way it goes on macOS
	LD_PRELOAD=$O/$rig.so timeout 60 "$O/gpu-check" /usr/lib/libvulkan_intel.so > "$O/$rig.txt" 2>&1
	grep -E '^rig: [0-9]+ lists, [0-9]+ commands, 0 broken; left: 0 bytes, 0 objects, [01] allocations, 0 lists unfinished$' "$O/$rig.txt" || { tail "$O/$rig.txt"; exit 1; }
	grep -c '^gpu-check: FAIL' "$O/$rig.txt" | grep -qx 5 || exit 1  # it ran all five, and nothing was drawn
done
grep -E '^rig: [1-9][0-9]+ calls through the macOS side, 0 mappings left, 0 wrong unmaps$' "$O/rig-shim.txt" || { tail "$O/rig-shim.txt"; exit 1; }
