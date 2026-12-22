// SPDX-License-Identifier: MIT
/* A user program's old-style SSE instruction met an address that is not a multiple of 16: Intel raises #GP, Rosetta does not
 * care, so Apple's Intel libraries for macOS 27 contain such places (VectorKit's camera: Maps died on its first picture).
 * This carries out the one instruction and moves on. C version of hao's sse_fixup.h (MIT, lythka); decoder and list are hao's.
 * The includer gives: sse_read, sse_write (0 = good), sse_debugged, sse_get, sse_put, sse_run and struct sse_host. */
#pragma once
#include "sse_align.h"

struct sse_work { unsigned char dst[16], src[16], mask[16]; unsigned int mxcsr; };

static void
sse_bytes(void *dst, const void *src, unsigned n)
{
	for (unsigned i = 0; i < n; i++) {
		((unsigned char *)dst)[i] = ((const unsigned char *)src)[i];
	}
}

/* reg: rax, rcx, rdx, rbx, rsp, rbp, rsi, rdi, r8 ... r15. Returns the instruction's length, or 0: nothing was changed. */
static unsigned
sse_repair(struct sse_host *host, unsigned long long rip, unsigned long long rflags, const unsigned long long reg[16])
{
	if (rflags & 0x100) {                           /* single stepping */
		return 0;
	}
	unsigned char code[15];
	unsigned n = 15;
	while (n && sse_read(host, rip, code, n)) {     /* the last instruction before an unreadable page */
		n--;
	}
	struct sse_align_insn d;
	if (!n || !sse_align_decode(code, n, &d)) {
		return 0;
	}
	unsigned long long ea = sse_align_address(&d, reg);
	if (!(ea & 15) || ea > 0x00007fffffffeff0ULL) {
		return 0;
	}
	if (d.store && (ea & 4095) > 4080) {            /* half a store could remain */
		return 0;
	}
	if (sse_debugged(host)) {
		return 0;
	}
	struct sse_work work;
	if (!d.store && sse_read(host, ea, work.src, 16)) {
		return 0;
	}
	unsigned char *xmm;
	unsigned int *mxcsr;
	if (!sse_get(host, &xmm, &mxcsr) || (*mxcsr & 0x1f80) != 0x1f80) {      /* only with masked exceptions */
		return 0;
	}
	if (d.store) {
		return sse_write(host, xmm + 16 * d.xmm, ea, 16) ? 0 : d.length;
	}
	sse_bytes(work.dst, xmm + 16 * d.xmm, 16);
	sse_bytes(work.mask, xmm, 16);
	work.mxcsr = *mxcsr;
	if (sse_align_ops[d.operation].kind == 1) {
		sse_bytes(work.dst, work.src, 16);
	} else {
		sse_run(host, &d, &work);
	}
	sse_bytes(xmm + 16 * d.xmm, work.dst, 16);
	*mxcsr = work.mxcsr;
	return sse_put(host) ? d.length : 0;
}
