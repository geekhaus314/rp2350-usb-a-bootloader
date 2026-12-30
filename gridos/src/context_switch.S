    .syntax unified
    .cpu cortex-m33
    .thumb

    .section .time_critical.grid_switch, "ax", %progbits

    .global grid_pendsv_handler
    .type grid_pendsv_handler, %function
    .thumb_func
grid_pendsv_handler:
    mrs     r0, psp
    stmdb   r0!, {r4-r11}
    stmdb   r0!, {r12, lr}         // pad keeps the stack 8-byte aligned
    bl      grid_switch_context
    ldmia   r0!, {r12, lr}
    ldmia   r0!, {r4-r11}
    msr     psp, r0
    isb
    bx      lr

    .global grid_start_first_cell
    .type grid_start_first_cell, %function
    .thumb_func
grid_start_first_cell:
    cpsid   i
    // r0 -> r4-r11, pad, lr, then hardware frame
    ldmia   r0!, {r4-r11}
    ldmia   r0!, {r12, lr}
    mov     r12, r0                // hardware frame base
    ldr     lr, [r12, #20]
    ldr     r1, [r12, #24]         // task PC
    add     r0, r12, #32
    msr     psp, r0
    movs    r0, #2
    msr     control, r0
    isb
    ldr     r3, [r12, #12]
    ldr     r2, [r12, #8]
    ldr     r0, [r12, #0]
    push    {r1}                   // thread mode now uses PSP
    ldr     r1, [r12, #4]
    cpsie   i
    pop     {pc}
