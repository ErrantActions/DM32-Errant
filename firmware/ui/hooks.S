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

    .section .text.ui_clock_gate,"ax",@progbits
    .global native_ui_clock_gate
native_ui_clock_gate:
    subi sp, sp, 32
    st.w r0, (sp, 0)
    st.w r1, (sp, 4)
    st.w r2, (sp, 8)
    st.w r3, (sp, 12)
    st.w r12, (sp, 16)
    st.w r13, (sp, 20)
    st.w r15, (sp, 24)
    bsr native_ui_owns_body
    bez r0, .Lclock_draw
    ld.w r0, (sp, 0)
    ld.w r1, (sp, 4)
    ld.w r2, (sp, 8)
    ld.w r3, (sp, 12)
    ld.w r12, (sp, 16)
    ld.w r13, (sp, 20)
    ld.w r15, (sp, 24)
    addi sp, sp, 32
    lrw r3, 0x0301ab92
    jmp r3
.Lclock_draw:
    ld.w r0, (sp, 0)
    ld.w r1, (sp, 4)
    ld.w r2, (sp, 8)
    ld.w r3, (sp, 12)
    ld.w r12, (sp, 16)
    ld.w r13, (sp, 20)
    ld.w r15, (sp, 24)
    addi sp, sp, 32
    andi r0, r0, 16
    rts

    .section .text.ui_draw_tail,"ax",@progbits
    .global native_ui_draw_tail
native_ui_draw_tail:
    subi sp, sp, 8
    st.w r0, (sp, 0)
    st.w r1, (sp, 4)
    bsr native_ui_after_draw
    ld.w r0, (sp, 0)
    ld.w r1, (sp, 4)
    addi sp, sp, 8
    addi sp, sp, 36
    pop r4-r5, r15

    .section .text.ui_event_tail,"ax",@progbits
    .global native_ui_event_tail
native_ui_event_tail:
    subi sp, sp, 8
    st.w r0, (sp, 0)
    st.w r1, (sp, 4)
    bsr native_ui_after_event
    ld.w r0, (sp, 0)
    ld.w r1, (sp, 4)
    addi sp, sp, 8
    addi sp, sp, 8
    pop r4-r6, r15
