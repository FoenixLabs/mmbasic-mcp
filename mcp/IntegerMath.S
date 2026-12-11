/* The SDK's 68000 libgcc and libc call these helpers even when application
 * code is built for a 68040 or 68060. Both LC cores have these integer ops. */
    .text
    .globl __mulsi3, __mulsi3_internal
    .hidden __mulsi3_internal
    .type __mulsi3,@function
    .type __mulsi3_internal,@function
__mulsi3:
__mulsi3_internal:
    move.l 4(%sp),%d0
    mulu.l 8(%sp),%d0
    rts
    .size __mulsi3,.-__mulsi3
    .size __mulsi3_internal,.-__mulsi3_internal

    .globl __udivsi3, __udivsi3_internal
    .hidden __udivsi3_internal
    .type __udivsi3,@function
    .type __udivsi3_internal,@function
__udivsi3:
__udivsi3_internal:
    move.l 4(%sp),%d0
    divu.l 8(%sp),%d0
    rts
    .size __udivsi3,.-__udivsi3
    .size __udivsi3_internal,.-__udivsi3_internal

    .globl __umodsi3
    .type __umodsi3,@function
__umodsi3:
    move.l 4(%sp),%d1
    divul.l 8(%sp),%d0:%d1
    rts
    .size __umodsi3,.-__umodsi3

    .globl __divsi3
    .type __divsi3,@function
__divsi3:
    move.l 4(%sp),%d0
    divs.l 8(%sp),%d0
    /* On INT32_MIN / -1 the destination stays INT32_MIN, as in libgcc. */
    rts
    .size __divsi3,.-__divsi3

    .globl __modsi3
    .type __modsi3,@function
__modsi3:
    move.l 4(%sp),%d1
    divsl.l 8(%sp),%d0:%d1
    bvc.s .Lmod_done
    moveq #0,%d0
.Lmod_done:
    rts
    .size __modsi3,.-__modsi3

    .section .note.GNU-stack,"",@progbits
