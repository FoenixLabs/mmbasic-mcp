/* MCP starts a PGZ on the user stack. Keep the supervisor transition here so
 * no C code or stack access runs on the supervisor stack. Both cores use
 * 16-byte cache lines and the DMA address is the buffer's physical address. */
    .bss
elevated_in_place:
    .byte 0
    .even

    .text
    .globl pcm_publish
    .type pcm_publish,@function
pcm_publish:
    move.l %d2,-(%sp)
    tst.b elevated_in_place
    bne.s .Lpush_in_place
    move.l %sp,%d2
    /* MCP revisions have checked the elevate selector in D0 or D1. */
    moveq #0x43,%d0
    moveq #0x43,%d1
    trap #15
    /* MCP 2.0.x switches SP to SSP; MCP 2.2+ elevates in-place with D0 == 0. */
    cmpa.l %d2,%sp
    bne.s .Lelevated_old
    tst.l %d0
    bne.s .Lunsupported
    st elevated_in_place

.Lpush_in_place:
    movea.l 8(%sp),%a0
    move.l 12(%sp),%d1
    movec %cacr,%d0
.Lloop_in_place:
    cpushl %dc,(%a0)
    lea 16(%a0),%a0
    subq.l #1,%d1
    bne.s .Lloop_in_place
    move.l (%sp)+,%d2
    rts

.Lelevated_old:
    /* Recover the arguments using the saved user stack address. */
    move.l %d2,%a1
    movea.l 8(%a1),%a0
    move.l 12(%a1),%d1
    movec %cacr,%d0
.Lpush:
    cpushl %dc,(%a0)
    lea 16(%a0),%a0
    subq.l #1,%d1
    bne.s .Lpush

    andi.w #0xdfff,%sr
    move.l (%sp)+,%d2
    rts

.Lunsupported:
    moveq #-1,%d0
    move.l (%sp)+,%d2
    rts
    .size pcm_publish,.-pcm_publish

    .section .note.GNU-stack,"",@progbits
