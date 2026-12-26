[section ram, code]
start:
    li r0, 7
    store r0, cell
    load r1, cell
    li r2, 2
    li r3, 65
    mov r0, r3
    wb r0
    add r0, r1, r2
    li r3, 9
    ne r0, r0, r3
    jnz r0, error
    sub r0, r1, r2
    li r3, 5
    ne r0, r0, r3
    jnz r0, error
    mul r0, r1, r2
    li r3, 14
    ne r0, r0, r3
    jnz r0, error
    udiv r0, r1, r2
    li r3, 3
    ne r0, r0, r3
    jnz r0, error
    umod r0, r1, r2
    li r3, 1
    ne r0, r0, r3
    jnz r0, error
    band r0, r1, r2
    li r3, 2
    ne r0, r0, r3
    jnz r0, error
    bor r0, r1, r2
    li r3, 7
    ne r0, r0, r3
    jnz r0, error
    bxor r0, r1, r2
    li r3, 5
    ne r0, r0, r3
    jnz r0, error
    shl r0, r1, r2
    li r3, 28
    ne r0, r0, r3
    jnz r0, error
    shr r0, r1, r2
    li r3, 1
    ne r0, r0, r3
    jnz r0, error
    eq r0, r1, r2
    li r3, 0
    ne r0, r0, r3
    jnz r0, error
    ne r0, r1, r2
    li r3, 1
    ne r0, r0, r3
    jnz r0, error
    ult r0, r1, r2
    li r3, 0
    ne r0, r0, r3
    jnz r0, error
    ule r0, r1, r2
    li r3, 0
    ne r0, r0, r3
    jnz r0, error
    ugt r0, r1, r2
    li r3, 1
    ne r0, r0, r3
    jnz r0, error
    uge r0, r1, r2
    li r3, 1
    ne r0, r0, r3
    jnz r0, error
    lt r0, r1, r2
    li r3, 0
    ne r0, r0, r3
    jnz r0, error
    le r0, r1, r2
    li r3, 0
    ne r0, r0, r3
    jnz r0, error
    gt r0, r1, r2
    li r3, 1
    ne r0, r0, r3
    jnz r0, error
    ge r0, r1, r2
    li r3, 1
    ne r0, r0, r3
    jnz r0, error
    div r0, r1, r2
    li r3, 3
    ne r0, r0, r3
    jnz r0, error
    mod r0, r1, r2
    li r3, 1
    ne r0, r0, r3
    jnz r0, error
    bnot r0, r1
    bnot r0, r0
    ne r0, r0, r1
    jnz r0, error
    lnot r0, r0
    jz r0, error
    lnot r0, r1
    jz r0, good
    jmp error
good:
    li r0, 0
    sub r1, r0, r1
    div r0, r1, r2
    li r3, 3
    add r0, r0, r3
    jnz r0, error
    mod r0, r1, r2
    li r3, 1
    add r0, r0, r3
    jnz r0, error
    lt r0, r1, r2
    jz r0, error
    li r3, cell
    li r0, 66
    stbyte r0, r3
    ldbyte r1, r3
    push r1
    call show
    push r0
    pop r2
    wb r2
    li r0, 10
    wb r0
    jmp done
error:
    li r0, 33
    wb r0
done:
    hlt
show:
    enter 4
    arg r0, 12
    lset r0, 0
    lget r1, 0
    wb r1
    li r2, 1
    add r0, r1, r2
    leave
    ret 4
cell: dd 0
