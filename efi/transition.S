// Isolated rehearsal object only. Never linked into the returning EFI programs.
// Microsoft x64 ABI: ECX = boot_args, EDX = pstart, R8 = scratch stack top.
// Requires a validated identity mapping below 4 GiB, firmware services exited,
// 4-level paging, PCIDE and CET disabled, and a quiesced platform.
// No interrupt handlers are installed here. NMI handling remains unresolved.
.text
.code64
.globl blade_transition
blade_transition:
    cli
    cld
    movl %ecx, %edi
    movl %edx, %esi
    movq %r8, %rsp
    leaq .Lgdt(%rip), %rax
    subq $16, %rsp
    movw $23, (%rsp)
    movq %rax, 2(%rsp)
    lgdt (%rsp)
    addq $16, %rsp
    pushq $8
    leaq .Lcompat(%rip), %rax
    pushq %rax
    lretq
.code32
.Lcompat:
    movw $16, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movw %ax, %fs
    movw %ax, %gs
    movl %cr0, %eax
    andl $0x7fffffff, %eax
    movl %eax, %cr0
    // Clear EFER.LME after leaving IA-32e. XNU sets LME and NXE itself.
    movl $0xc0000080, %ecx
    rdmsr
    andl $0xfffffeff, %eax
    wrmsr
    movl %edi, %eax
    jmp *%esi
.balign 8
.Lgdt:
    .quad 0
    .quad 0x00cf9b000000ffff
    .quad 0x00cf93000000ffff
