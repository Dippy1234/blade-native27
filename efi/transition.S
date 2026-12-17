// Isolated rehearsal object only. Never linked into the returning EFI programs.
// Microsoft x64 ABI: ECX = boot_args, EDX = pstart, R8 = scratch stack top.
// Requires a validated identity mapping below 4 GiB, firmware services exited,
// 4-level paging, PCIDE and CET disabled, and a quiesced platform.
// The temporary GDT retains the current code selector. Install the IDT
// first, then point its IA-32e gates at the selector shared with XNU.
.text
.code64
.globl blade_transition
blade_transition:
    cli
    cld
    movl %ecx, %edi
    movl %edx, %esi
    movq %r8, %rsp
    movw %cs, %ax
    cmpw -8158(%rsp), %ax
    jne .Lstop
    lidt -7680(%rsp)
    lgdt -7664(%rsp)
    // Aligned selector stores preserve the other gate fields.
    movw $8, %ax
    .irp vector,2,8,13,14,18
    movw %ax, (-8192+16*\vector+2)(%rsp)
    .endr
    pushq $0x50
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
.org 160, 0x90
.Lstop:
    cli
    hlt
    jmp .Lstop
.balign 8,0x90
