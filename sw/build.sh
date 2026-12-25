# usage: sw/build.sh game2|bench2      builds a board program into build/ (LANES must match the bitstream, default 1)
. "$(dirname "$0")/../env.sh"; need "$ARM-gcc.exe" "检查 paths.txt 里的 SDK"; N=$1; S="$ROOT/sw"; O="$B/obj"; M="$S/$N.c"; [ -f "$M" ] || M="$ROOT/tb/$N.c"; need "$M" "名字写错了？"
S=$(cygpath -m "$S"); O=$(cygpath -m "$O"); M=$(cygpath -m "$M"); C="-mcpu=cortex-a9 -mfloat-abi=hard -Wall -I$S/board/include -I$S -DUSE_PL -DLANES=${LANES:-1}"; L=
for f in "$S/rules2.c" "$S/think2.c" "$M" "$S/pl2.c"; do o="$O/$(basename "$f" .c).o"; "$ARM-gcc" $C -DBOARD -mfpu=vfpv3 -O2 -c "$f" -o "$o" || exit 1; L="$L $o"; done
for f in think2_vec solve2; do "$ARM-gcc" $C -mfpu=neon -O3 -c "$S/$f.c" -o "$O/$f.o" || exit 1; L="$L $O/$f.o"; done
"$ARM-gcc" -mcpu=cortex-a9 -mfpu=vfpv3 -mfloat-abi=hard -Wl,--build-id=none -specs="$S/board/Xilinx.spec" -Wl,--defsym=_HEAP_SIZE=0x100,--defsym=_STACK_SIZE=0x4000 -Wl,-T,"$S/board/ocm.ld" -L"$S/board/lib" -o "$W/build/${N}_pl.elf" $L -Wl,--start-group,-lxil,-lgcc,-lc,--end-group || exit 1
"$ARM-size" "$W/build/${N}_pl.elf"
