# usage: hw/report.sh LANES[TAG]      prints size, timing and power from the reports after routing
. "$(dirname "$0")/../env.sh"; D="$B/chip_$1"; need "$D/utilization.rpt" "先运行 hw/full.sh $1"
echo "lanes $1"; grep -E "\| Slice LUTs  |\| Slice Registers  |\| Block RAM Tile|\| DSPs  " "$D/utilization.rpt" | sort -u; grep -E "\|   (  )?(  )?(think|ila|gpio|gp0) " "$D/utilization_hier.rpt" | tr -s ' ' | cut -c1-150; grep -A2 "WNS(ns)" "$D/timing.rpt" | sed -n 3p; grep -E "Total On-Chip|Dynamic \(W|\| +(ps7|think|ila)" "$D/power.rpt" | head -6
