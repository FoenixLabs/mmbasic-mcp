    .section .note.GNU-stack,"",@progbits
    .text
    .globl McpNetTrap
McpNetTrap:
    movem.l %d2-%d5,-(%sp)
    move.l 20(%sp),%d0
    move.l 24(%sp),%d1
    move.l 28(%sp),%d2
    move.l 32(%sp),%d3
    move.l 36(%sp),%d4
    move.l 40(%sp),%d5
    trap #15
    movem.l (%sp)+,%d2-%d5
    rts
