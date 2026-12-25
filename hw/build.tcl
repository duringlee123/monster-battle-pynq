# vivado -mode batch -source build.tcl -tclargs LANES STRATEGY [TAG]   (result in build/chip_LANESTAG)
lassign $argv lanes strat tag
set here [file dirname [file normalize [info script]]]
set mon_dir [file normalize $here/../build/chip_$lanes$tag]
create_project monster $mon_dir -part xc7z020clg400-1 -force
set_property board_part www.digilentinc.com:pynq-z1:part0:1.0 [current_project]
set_property ip_repo_paths [file normalize $here/../build/hls_$lanes$tag/prj/s1/impl/ip] [current_project]
update_ip_catalog
create_bd_design system
create_bd_cell -type ip -vlnv xilinx.com:ip:processing_system7:5.5 ps7
apply_bd_automation -rule xilinx.com:bd_rule:processing_system7 -config {apply_board_preset "1"} [get_bd_cells ps7]
set_property -dict {CONFIG.PCW_FPGA0_PERIPHERAL_FREQMHZ 100 CONFIG.PCW_USE_M_AXI_GP0 1 CONFIG.PCW_USE_FABRIC_INTERRUPT 0} [get_bd_cells ps7]
create_bd_cell -type ip -vlnv local:hls:think2_hls:1.0 think
create_bd_cell -type ip -vlnv xilinx.com:ip:axi_gpio:2.0 gpio
set_property -dict {CONFIG.C_IS_DUAL 1 CONFIG.C_GPIO_WIDTH 4 CONFIG.C_GPIO2_WIDTH 3 CONFIG.C_ALL_OUTPUTS 1 CONFIG.C_ALL_OUTPUTS_2 1} [get_bd_cells gpio]
create_bd_cell -type ip -vlnv xilinx.com:ip:proc_sys_reset:5.0 rst
create_bd_cell -type ip -vlnv xilinx.com:ip:axi_interconnect:2.1 gp0
set_property -dict {CONFIG.NUM_SI 1 CONFIG.NUM_MI 2} [get_bd_cells gp0]
# ILA: which engine is busy (3 marker bits written by the ARM) and the done line of the HLS block
create_bd_cell -type ip -vlnv xilinx.com:ip:ila:6.2 ila
set_property -dict {CONFIG.C_MONITOR_TYPE Native CONFIG.C_NUM_OF_PROBES 2 CONFIG.C_PROBE0_WIDTH 3 CONFIG.C_PROBE1_WIDTH 1 CONFIG.C_DATA_DEPTH 16384 CONFIG.C_EN_STRG_QUAL 0} [get_bd_cells ila]
foreach p {ps7/M_AXI_GP0_ACLK rst/slowest_sync_clk think/ap_clk gpio/s_axi_aclk gp0/ACLK gp0/S00_ACLK gp0/M00_ACLK gp0/M01_ACLK ila/clk} {connect_bd_net [get_bd_pins ps7/FCLK_CLK0] [get_bd_pins $p]}
connect_bd_net [get_bd_pins ps7/FCLK_RESET0_N] [get_bd_pins rst/ext_reset_in]
foreach p {think/ap_rst_n gpio/s_axi_aresetn gp0/ARESETN gp0/S00_ARESETN gp0/M00_ARESETN gp0/M01_ARESETN} {connect_bd_net [get_bd_pins rst/peripheral_aresetn] [get_bd_pins $p]}
connect_bd_intf_net [get_bd_intf_pins ps7/M_AXI_GP0] [get_bd_intf_pins gp0/S00_AXI]
connect_bd_intf_net [get_bd_intf_pins gp0/M00_AXI] [get_bd_intf_pins think/s_axi_CTRL]
connect_bd_intf_net [get_bd_intf_pins gp0/M01_AXI] [get_bd_intf_pins gpio/S_AXI]
connect_bd_net [get_bd_pins gpio/gpio2_io_o] [get_bd_pins ila/probe0]
connect_bd_net [get_bd_pins think/interrupt] [get_bd_pins ila/probe1]
create_bd_port -dir O -from 3 -to 0 led
connect_bd_net [get_bd_pins gpio/gpio_io_o] [get_bd_ports led]
create_bd_addr_seg -range 64K -offset 0x43C00000 [get_bd_addr_spaces ps7/Data] [get_bd_addr_segs think/s_axi_CTRL/Reg] SEG_think
create_bd_addr_seg -range 64K -offset 0x41200000 [get_bd_addr_spaces ps7/Data] [get_bd_addr_segs gpio/S_AXI/Reg] SEG_gpio
validate_bd_design
save_bd_design
set f [open $mon_dir/led.xdc w]
foreach {i p} {0 R14 1 P14 2 N16 3 M14} {puts $f "set_property -dict {PACKAGE_PIN $p IOSTANDARD LVCMOS33} \[get_ports {led\[$i\]}\]"}
close $f
add_files -fileset constrs_1 $mon_dir/led.xdc
set_property synth_checkpoint_mode None [get_files system.bd]
generate_target all [get_files system.bd]
add_files -norecurse [make_wrapper -files [get_files system.bd] -top]
set_property top system_wrapper [current_fileset]
update_compile_order -fileset sources_1
if {$strat ne "Default"} {set_property strategy $strat [get_runs impl_1]}
launch_runs impl_1 -to_step write_bitstream -jobs 6
wait_on_run impl_1
if {[get_property PROGRESS [get_runs impl_1]] ne "100%"} {puts "MONSTER FAILED"; exit 1}
open_run impl_1
report_utilization -file $mon_dir/utilization.rpt
report_utilization -hierarchical -file $mon_dir/utilization_hier.rpt
report_timing_summary -file $mon_dir/timing.rpt
report_power -file $mon_dir/power.rpt
write_debug_probes -force $mon_dir/monster.ltx
puts "MONSTER WNS [get_property SLACK [get_timing_paths -delay_type max -max_paths 1]] WHS [get_property SLACK [get_timing_paths -delay_type min -max_paths 1]]"
file copy -force $mon_dir/monster.runs/impl_1/system_wrapper.bit $mon_dir/monster.bit
puts "MONSTER DONE"
exit
