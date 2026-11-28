/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
    .section .text.ui_home_tail,"ax",@progbits
    .global native_ui_home_tail
native_ui_home_tail:
    bsr native_ui_home_ready
    addi sp, sp, 52
    pop r4, r15
