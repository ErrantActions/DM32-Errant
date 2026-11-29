/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
ENTRY(ui_l01_channel_probe)
MEMORY {
    PATCH_FLASH (rx) : ORIGIN = 0x030EA000, LENGTH = 0xC000
    PATCH_RAM (rw) : ORIGIN = 0x18005000, LENGTH = 0x1000
}
SECTIONS {
    .text : {
        KEEP(*(.text.ui_l01_channel_probe))
        *(.text .text.*)
    } > PATCH_FLASH
    .rodata : { *(.rodata .rodata.*) } > PATCH_FLASH
    .data : { *(.data .data.*) } > PATCH_RAM
    .bss (NOLOAD) : { *(.bss .bss.* COMMON) } > PATCH_RAM
    ASSERT(SIZEOF(.data) == 0, "Service probe must initialize its own state")
}
