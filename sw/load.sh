# usage: sw/load.sh      loads the game onto the board and leaves it running
. "$(dirname "$0")/../env.sh"; need "$B/game2_pl.elf" "先运行 sw/build.sh game2"; need "$B/monster2.bit" "先编译电路，或找组员要这个文件"; server
for i in 1 2 3; do timeout 40 "$SDK/bin/xsct.bat" "$W/sw/board/run.tcl" "$W/build/game2_pl.elf" "$W/build/monster2.bit" start > "$B/load.txt" 2>&1; grep -q RUNNING "$B/load.txt" && { echo RUNNING; exit 0; }; sleep 6; done
echo "没有连上板子：检查 USB 线和电源开关，详情在 build/load.txt"; exit 1
