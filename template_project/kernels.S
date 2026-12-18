// ABI: input, weights, K, byte stride between weight rows, int32 output.
// The caller supplies four weight rows for tile=4, and one for tile=1.
.option norvc
.option norelax
.text
.macro load dst, base, pi
.if \pi
    cv.lw \dst, (\base), 4
.else
    lw \dst, 0(\base)
    addi \base, \base, 4
.endif
.endm

.macro dot acc, input, weight, accumulate
.if \accumulate
    cv.sdotsp.b \acc, \input, \weight
.else
    cv.dotsp.b \weight, \input, \weight
    add \acc, \acc, \weight
.endif
.endm

.macro channel acc, ptr, pi, accumulate
    load t1, \ptr, \pi
    dot \acc, t0, t1, \accumulate
.endm

.macro kernel name, tile, pi, hw, accumulate, unroll, poststore=0, stage=0
.balign 4
.globl \name
.type \name,@function
\name:
    or t0, a0, a1
.if \tile == 4
    or t0, t0, a3
.endif
    andi t0, t0, 3
    bnez t0, scalar\tile
    li t3, 0
.if \tile == 4
    add a5, a1, a3
    add a6, a5, a3
    add a7, a6, a3
    li t4, 0
    li t5, 0
    li t6, 0
.endif
.if \unroll == 2
    srli t2, a2, 3
    andi a2, a2, 7
.else
    srli t2, a2, 2
    andi a2, a2, 3
.endif
    beqz t2, .Ltail\@
.if \hw
    // cv.setup 0,t2,end. Noncompressed instruction distance in words,
    // from setup to the first instruction after the body (exclusive end).
    cv.setup 0, t2, \name\()_end
.endif
.globl \name\()_body
\name\()_body:
    load t0, a0, \pi
.if \unroll == 2
    // Stage both word pairs before consuming them. Tile one only.
    load t1, a1, \pi
    load a5, a0, \pi
    load a6, a1, \pi
    dot t3, t0, t1, \accumulate
    dot t3, a5, a6, \accumulate
.else
.if \stage
    // a3 becomes available once all four weight row pointers are formed.
    load t1, a1, \pi
    load a3, a5, \pi
    dot t3, t0, t1, \accumulate
    dot t4, t0, a3, \accumulate
    load t1, a6, \pi
    load a3, a7, \pi
    dot t5, t0, t1, \accumulate
    dot t6, t0, a3, \accumulate
.else
    channel t3, a1, \pi, \accumulate
.if \tile == 4
    channel t4, a5, \pi, \accumulate
    channel t5, a6, \pi, \accumulate
    channel t6, a7, \pi, \accumulate
.endif
.endif
.endif
.if !\hw
    addi t2, t2, -1
    bnez t2, \name\()_body
.endif
.globl \name\()_end
\name\()_end:
.Ltail\@:
    beqz a2, .Lstore\@
.Lbyte\@:
    lb t0, 0(a0)
    addi a0, a0, 1
    tailchannel t3, a1
.if \tile == 4
    tailchannel t4, a5
    tailchannel t5, a6
    tailchannel t6, a7
.endif
    addi a2, a2, -1
    bnez a2, .Lbyte\@
.Lstore\@:
.if \poststore
    cv.sw t3, (a4), 4
    cv.sw t4, (a4), 4
    cv.sw t5, (a4), 4
    sw t6, 0(a4)
.else
    sw t3, 0(a4)
.if \tile == 4
    sw t4, 4(a4)
    sw t5, 8(a4)
    sw t6, 12(a4)
.endif
.endif
    ret
.size \name, .-\name
.endm

.macro tailchannel acc, ptr
    lb t1, 0(\ptr)
    addi \ptr, \ptr, 1
    mul t1, t1, t0
    add \acc, \acc, t1
.endm

.macro family tile
    kernel dot\tile,     \tile, 0, 0, 0, 1
    kernel sdot\tile,    \tile, 0, 0, 1, 1
    kernel pi\tile,      \tile, 1, 0, 1, 1
    kernel hw\tile,      \tile, 0, 1, 1, 1
    kernel pihw\tile,    \tile, 1, 1, 1, 1
.endm
family 1
family 4
kernel pi1u2,   1, 1, 0, 1, 2
kernel pihw1u2, 1, 1, 1, 1, 2
kernel pihw4store, 4, 1, 1, 1, 1, 1
kernel staged4, 4, 1, 1, 1, 1, 0, 1
