# usage: tb/check.sh      self-check on the board: C, NEON and HLS must give the same numbers. Needs build/bench2_pl.elf and build/monster2.bit
. "$(dirname "$0")/../env.sh"; need "$B/bench2_pl.elf" "先运行 sw/build.sh bench2"; need "$B/monster2.bit" "先编译电路，或找组员要这个文件"; server
A=$("$ARM-nm.exe" "$W/build/bench2_pl.elf" | grep " result$" | cut -d' ' -f1)
rm -f "$B/check.bin"
for i in 1 2 3; do timeout 40 "$SDK/bin/xsct.bat" "$W/sw/board/run.tcl" "$W/build/bench2_pl.elf" "$W/build/monster2.bit" check 0x$A 68 "$W/build/check.bin" > "$B/load.txt" 2>&1; [ -f "$B/check.bin" ] && break; grep -q "no targets" "$B/load.txt" || break; sleep 6; done
[ -f "$B/check.bin" ] || { echo "没有连上板子：检查 USB 线和电源开关，详情在 build/load.txt"; exit 1; }
"$PYTHON" - "$W/build/check.bin" <<'P' | tee "$B/check.txt"
import sys,struct
v=struct.unpack("<17I",open(sys.argv[1],"rb").read()[:68]); magic,modes,pos,runs=v[:4]; bad,us,hsh=v[4:7],v[7:10],v[10:13]; bat,err,cells,busy=v[13:]
print(f"positions {pos}, cells {cells}, {runs} per cell, {bat} simulated battles per version, error flag {err}")
for m,n in enumerate(["C","NEON","HLS"][:modes]): print(f"{n:5s} {us[m]/1e3:10.3f} ms  {bat/us[m]:9.4f} M battles/s  {us[0]/us[m]:8.2f}x  different numbers {bad[m]}  hash {hsh[m]:08x}")
if modes>2: print(f"HLS block itself busy {busy/1e3:.3f} ms = {bat/busy:.1f} M battles/s; the rest is moving data")
P
