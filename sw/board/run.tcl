# xsct run.tcl ELF BIT|- MODE [RESULT_ADDR RESULT_BYTES OUTFILE]
# PYNQ-Z1. Loads into volatile memory over JTAG only; nothing is written to flash or SD.
# MODE = check: wait for the self-check and save its result.  MODE = start: leave the program running.
lassign $argv elf bit mode res nbytes out
set here [file dirname [file normalize [info script]]]
connect -url tcp:127.0.0.1:43121
targets -set -filter {name =~ "ARM Cortex-A9 MPCore #0"}
rst -system
after 1000
source [file join $here pynq_ps7_init.tcl]
ps7_init
if {$bit ne "-"} {
    targets -set -filter {name =~ "xc7z020"}
    fpga -file $bit
    puts "FPGA programmed"
    targets -set -filter {name =~ "ARM Cortex-A9 MPCore #0"}
}
ps7_post_config
dow $elf
con
if {$mode eq "start"} { puts "RUNNING"; disconnect; exit }
set ok 0
for {set i 0} {$i<120} {incr i} { after 200; if {[mrd -force -value $res]==0xB19D600D} {set ok 1; break} }
stop
if {!$ok} { puts "NOT FINISHED"; puts [rrd pc]; puts [mrd -force $res 24]; disconnect; exit 1 }
mrd -force -bin -file $out $res [expr {$nbytes/4}]
disconnect
exit
