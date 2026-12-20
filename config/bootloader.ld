MEMORY
{
    rom (rx) : ORIGIN = 0x08000000, LENGTH = 8K
    ram (rwx) : ORIGIN = 0x20000000, LENGTH = 64K
}
INCLUDE cortex-m-generic.ld
SECTIONS
{
    .boot_info 0x08001ff0 : { KEEP(*(.boot_info)) } > rom
}
