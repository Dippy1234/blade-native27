/* void blade_sha_kernel(uint32_t state[8], const uint8_t *at, unsigned long blocks): blade_sha_blocks with the owner's vector registers kept.
   No interrupts in between: the way out of an interrupt (hndl_allintrs) may set TS, and the next vector instruction then loads
   the thread's saved registers over ours. That gave wrong sums and a laptop that did not start (27 Dec 2026). TS (registers not loaded for this thread) comes back as it was. */
.text
.globl _blade_sha_kernel
.p2align 4
_blade_sha_kernel:
	pushq %rbp
	movq %rsp, %rbp
	pushq %rbx
	pushfq
	andq $-16, %rsp
	subq $256, %rsp
#ifndef BLADE_SHA_TEST
	cli
	movq %cr0, %rbx
	clts
#endif
	.irp n, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
	movaps %xmm\n, 16*\n(%rsp)
	.endr
	callq _blade_sha_blocks
	.irp n, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
	movaps 16*\n(%rsp), %xmm\n
	.endr
#ifndef BLADE_SHA_TEST
	testb $8, %bl
	jz 1f
	movq %rbx, %cr0
1:
#endif
	movq -8(%rbp), %rbx
#ifndef BLADE_SHA_TEST
	leaq -16(%rbp), %rsp
	popfq
#endif
	movq %rbp, %rsp
	popq %rbp
	retq
