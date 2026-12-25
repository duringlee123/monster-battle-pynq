# usage: hw/full.sh LANES [STRATEGY] [TAG]      about 15 minutes. Builds the whole chip around the packaged IP, copies the bitstream to build/monster2.bit
. "$(dirname "$0")/../env.sh"; L=${1:-1}; T=$L$3; need "$B/hls_$T/prj/s1/impl/ip/component.xml" "先运行 hls/syn.sh $L"; rm -rf "$B/chip_$T"
(cd "$B" && "$VIVADO/bin/vivado.bat" -mode batch -source "$W/hw/build.tcl" -notrace -nojournal -log "chip_$T.log" -tclargs $L ${2:-Default} $3 > "vivado_$T.log" 2>&1)
grep -E "MONSTER|^ERROR|CRITICAL|error" "$B/vivado_$T.log" | head -8; bash "$ROOT/hw/report.sh" $T && cp "$B/chip_$T/monster.bit" "$B/monster2.bit" && echo "build/monster2.bit OK"
