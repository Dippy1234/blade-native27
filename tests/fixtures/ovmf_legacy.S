// Verifies the state delivered to the 32-bit entry point.
.text
.code32
.globl legacy_checkpoint
legacy_checkpoint:
    cmpw $2, 2(%eax)
    jne .Lbad
    leal 8192(%eax), %edx
    cmpl %edx, 1032(%eax)
    jne .Lbad
    cmpl $0, 1036(%eax)
    je .Lbad
    cmpl $40, 1040(%eax)
    jb .Lbad
    cmpl $1, 1044(%eax)
    jne .Lbad
    leal 7168(%eax), %edx
    cmpl %edx, 1104(%eax)
    jne .Lbad
    cmpl $0x20494249, (%edx)
    jne .Lbad
    cmpl $0, 88(%edx)
    jne .Lbad
    cmpl $0, 92(%edx)
    jne .Lbad
    cmpl $1, 104(%edx)
    jne .Lbad
    cmpl $0x8868e871, 120(%edx)
    jne .Lbad
    movl %cr0, %edx
    testl $0x80000000, %edx
    jne .Lbad
    movl $0xc0000080, %ecx
    rdmsr
    testl $0x500, %eax
    jne .Lbad
    // QEMU fixture only. Read PCI config for the xHCI at 00:02.0
    // after ExitBootServices and restore the config address latch.
    movw $0xcf8, %dx
    inl %dx, %eax
    movl %eax, %edi
    movl $0x80001000, %eax
    outl %eax, %dx
    addw $4, %dx
    inl %dx, %eax
    movl %eax, %esi
    subw $4, %dx
    movl $0x80001004, %eax
    outl %eax, %dx
    addw $4, %dx
    inl %dx, %eax
    movl %eax, %ebx
    subw $4, %dx
    movl %edi, %eax
    outl %eax, %dx
    cmpl $0x000d1b36, %esi
    jne .Lbad
    testl $4, %ebx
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
    .asciz "Legacy checkpoint verified boot arguments, CPU mode and idle xHCI\n"
.Lfail:
    .asciz "FAIL legacy CPU mode, boot arguments or xHCI bus mastering\n"
