# usage: tb/cosim.sh [LANES]      about 10 minutes. Runs the generated Verilog against the plain C version
. "$(dirname "$0")/../env.sh"; L=${1:-1}; D="$B/cosim_$L"; rm -rf "$D"; mkdir -p "$D"; cp "$ROOT"/hls/think2_hls.cpp "$ROOT"/hls/think2_hls.h "$ROOT"/tb/tb2.cpp "$D/"; sed -i 's#"\.\./sw/#"../../sw/#g' "$D/tb2.cpp"
cat > "$D/cosim.tcl" <<P
open_project -reset prj
set_top think2_hls
add_files think2_hls.cpp -cflags "-DLANES=$L"
add_files -tb tb2.cpp -cflags "-DLANES=$L -DPOSN=6 -DMAXJ=9"
open_solution -reset s1
set_part {xc7z020clg400-1}
create_clock -period 10
set_clock_uncertainty 2.5
csim_design
csynth_design
cosim_design
exit
P
(cd "$D" && "$VIVADO/bin/vivado_hls.bat" -f cosim.tcl > "$B/cosim_$L.log" 2>&1); grep -E "different numbers|co-simulation|FAIL|^ERROR" "$B/cosim_$L.log" | head; grep -E "Verilog" "$D"/prj/s1/sim/report/*cosim.rpt
