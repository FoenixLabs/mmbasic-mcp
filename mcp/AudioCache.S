/* MCP starts a PGZ on the user stack. Keep the supervisor transition here so
 * no C code or stack access runs on the supervisor stack. Both cores use
 * 16-byte cache lines and the DMA address is the buffer's physical address. */
    .text
    .globl pcm_publish
    .type pcm_publish,@function
pcm_publish:
    move.l %d2,-(%sp)
    move.l %sp,%d2
    /* MCP revisions have checked the elevate selector in D0 or D1. */
    moveq #0x43,%d0
    moveq #0x43,%d1
    trap #15
    move.l %sp,%d0
    cmp.l %d2,%d0
    beq.s .Lunsupported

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
