/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
    .section .text.ui_home_tail,"ax",@progbits
    .global native_ui_home_tail
native_ui_home_tail:
    bsr native_ui_home_ready
    addi sp, sp, 52
    pop r4, r15

    .section .text.ui_mode_badge_tail,"ax",@progbits
    .global native_ui_mode_badge_tail
native_ui_mode_badge_tail:
    bsr native_ui_mode_badge
    pop r4-r6, r15

    .section .text.ui_legacy_mode_badge,"ax",@progbits
    .global native_ui_legacy_mode_badge
native_ui_legacy_mode_badge:
    push r4-r6, r15
    subi sp, sp, 8
    zextb r0, r0
    lrw r3, 0x0302f556
    jmp r3
