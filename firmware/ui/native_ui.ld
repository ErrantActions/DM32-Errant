/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
ENTRY(native_ui_home_tail)
MEMORY {
    UI_FLASH (rx) : ORIGIN = 0x030ea000, LENGTH = 0xc000
    UI_RAM (rw) : ORIGIN = 0x18005000, LENGTH = 0x1000
}
SECTIONS {
    .text : { KEEP(*(.text.ui_home_tail)) *(.text*) } > UI_FLASH
    .rodata : { *(.rodata*) } > UI_FLASH
    .data : { *(.data*) } > UI_RAM
    .bss (NOLOAD) : { KEEP(*(.bss.native_ui_state)) *(.bss*) *(COMMON) } > UI_RAM
    /DISCARD/ : { *(.comment*) *(.note*) *(.eh_frame*) }
}
ASSERT(SIZEOF(.data) == 0, "Native UI must not require initialized RAM data")
