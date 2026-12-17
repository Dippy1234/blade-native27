// Test-only Multiboot shim. The production EFI transition is loaded verbatim
// at STUB. All addresses here refer to the private emulated machine.
.section .text,"ax"
.code32
.globl _start
_start:
    cli
    cld
    lgdt test_gdtr
    movl $test_pd, %edi
    movl $64, %ecx
    movl $0x83, %eax             // Identity map the first 128 MiB.
1:  movl %eax, (%edi)
    addl $0x200000, %eax
    addl $8, %edi
    loop 1b
    movl $test_pd, %eax
    orl $3, %eax
    movl %eax, test_pdpt
    movl $test_pdpt, %eax
    orl $3, %eax
    movl %eax, test_pml4
    movl %cr4, %eax
    orl $0x20, %eax
    movl %eax, %cr4
    movl $test_pml4, %eax
    movl %eax, %cr3
    movl $0xc0000080, %ecx
    rdmsr
    orl $0x900, %eax
    wrmsr
    movl %cr0, %eax
    orl $0x80010000, %eax
    movl %eax, %cr0
    ljmp $8, $long_mode

.code64
long_mode:
    movw $16, %ax
    movw %ax, %ss
    movl $ARGS, %ecx
    movl $PSTART, %edx
    movl $ARGS, %r8d
    movl $STUB, %eax
    jmp *%rax

.section .rodata,"a"
.balign 8
test_gdt:
    .quad 0, 0x00af9b000000ffff, 0x00cf93000000ffff
test_gdtr:
    .word .-test_gdt-1
    .long test_gdt

.section .bss,"aw",@nobits
.balign 4096
test_pml4: .skip 4096
test_pdpt: .skip 4096
test_pd: .skip 4096

.section .payload,"aw"
.incbin PAYLOAD_PATH
.section .scratch,"aw"
.incbin SCRATCH_PATH
.section .transition,"ax"
.incbin STUB_PATH
