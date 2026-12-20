# DESTRUCTIVE: erases and replaces the Flash pages occupied by the supplied image.
# Expects an unlocked STM32F107. Does not change option bytes.
gdb_port disabled
tcl_port disabled
telnet_port disabled
if {![info exists swd_khz]} {
    set swd_khz 100
}
adapter speed $swd_khz
reset_config none

if {![info exists image]} {
    error "Set image to the firmware image before programming."
}
if {![file isfile $image]} {
    error "Build $image before programming."
}

init
reset halt
set device_id [lindex [read_memory 0xe0042000 32 1] 0]
if {$device_id != 0x10016418} {
    error [format "Unexpected DBGMCU_IDCODE 0x%08x" $device_id]
}
if {[lindex [read_memory 0x4002201c 32 1] 0] & 2} {
    error "Readout protection is active. This script does not unlock the target."
}

echo [capture [list flash write_image erase $image]]
echo [capture [list verify_image $image]]
reset run
shutdown
