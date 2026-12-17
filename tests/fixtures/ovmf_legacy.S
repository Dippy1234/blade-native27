// Verifies the state delivered to the 32-bit entry point.
.text
.code32
.globl legacy_checkpoint
legacy_checkpoint:
    cmpw $2, 2(%eax)
    jne .Lbad
    leal 4096(%eax), %edx
    cmpl %edx, 1032(%eax)
    jne .Lbad
    cmpl $0, 1036(%eax)
    je .Lbad
    cmpl $40, 1040(%eax)
    jb .Lbad
    cmpl $1, 1044(%eax)
    jne .Lbad
    movl %cr0, %edx
    testl $0x80000000, %edx
    jne .Lbad
    movl $0xc0000080, %ecx
    rdmsr
    testl $0x500, %eax
    jne .Lbad
    call 1f
1:  popl %esi
    addl $(.Lok-1b), %esi
    jmp .Lprint
.Lbad:
    call 2f
2:  popl %esi
    addl $(.Lfail-2b), %esi
.Lprint:
    lodsb
    testb %al, %al
    jz .Lstop
    outb %al, $0xe9
    jmp .Lprint
.Lstop:
    cli
    hlt
    jmp .Lstop
.Lok:
    .asciz "Legacy checkpoint verified boot arguments and CPU mode\n"
.Lfail:
    .asciz "FAIL legacy CPU mode or boot arguments\n"
