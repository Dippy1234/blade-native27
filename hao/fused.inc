/* hao/fused.inc: ARM's fused multiply-add with the processor's own (FMA3), instead of about 100 SSE2 instructions. Included in jit.c.
 * It computes first and looks at the result: from twice the smallest normal number up to the largest one, and exact zeros, ARM and Intel agree in
 * value, rounding and flags. Everything else goes to the interpreter with MXCSR as it was. Drafted by agy (Gemini); tests/test_fused.py. */
/* Packed base opcodes in map 0F38 (bit 0 = 0 packed, 1 scalar).
 * 213: dst = +-a*dst +- b;  231: dst = +-a*b +- dst. */
enum {
    VFMA_ADD213 = 0xA8, VFMA_SUB213 = 0xAA, VFMA_NADD213 = 0xAC, VFMA_NSUB213 = 0xAE,
    VFMA_ADD231 = 0xB8, VFMA_SUB231 = 0xBA, VFMA_NADD231 = 0xBC, VFMA_NSUB231 = 0xBE,
};

/* VEX.128.66.0F38.W{0,1}: dst = ModRM.reg, a = VEX.vvvv, b = ModRM.rm. */
static void x_vfma_rr(xbuf *buf, uint8_t op, bool dbl, bool packed, int dst, int a, int b)
{
    uint8_t r  = (dst & 8) ? 0 : 0x80;
    uint8_t bb = (b   & 8) ? 0 : 0x20;
    xb_u8(buf, 0xC4);
    xb_u8(buf, (uint8_t)(r | 0x40 | bb | 0x02));                     /* ~R ~X(1) ~B m=0F38 */
    xb_u8(buf, (uint8_t)((dbl ? 0x80 : 0) | ((~a & 0xF) << 3) | 1)); /* W ~vvvv L=0 pp=66  */
    xb_u8(buf, (uint8_t)(op | (packed ? 0 : 1)));
    xb_u8(buf, (uint8_t)(0xC0 | ((dst & 7) << 3) | (b & 7)));
}

/* xmm4 |= active single lanes of `s` that are subnormal (e == 0 && |s| != 0).
 * Requires vfp_constants (xmm5=0, xmm6=0x7fffffff, xmm7=0x7f800000); clobbers xmm2, xmm3. */
static void vfp_subnormal(tctx *t, int s)
{
    P(0x6F, 2, s); P(0xDB, 2, 7); P(0x76, 2, 5);                     /* e == 0 */
    P(0x6F, 3, s); P(0xDB, 3, 6); P(0x76, 3, 5);                     /* |s| == 0 */
    P(0xDF, 3, 2); P(0xEB, 4, 3);                                    /* e == 0 && |s| != 0 */
}

/* xmm4 |= active double lanes of `s` that are subnormal (e == 0 && |s| != 0).
 * Requires vfp_constants64 (xmm10-12); clobbers xmm3, xmm5. */
static void vfp_subnormal64(tctx *t, int s)
{
    P(0x6F, 3, s); P(0xDB, 3, 11); P38(0x29, 3, 12);                 /* e == 0 */
    P(0x6F, 5, s); P(0xDB, 5, 10); P38(0x29, 5, 12);                 /* |s| == 0 */
    P(0xDF, 5, 3); P(0xEB, 4, 5);                                    /* e == 0 && |s| != 0 */
}

static void t_vfp_fma(tctx *t, bool sub, unsigned rd, unsigned rn, unsigned rm, int idx, int Q, uint32_t insn, uint64_t pc)
{
    if (!(t->cpu & HAO_CPU_FMA)) {
        t_vfp_fma_sse2(t, sub, rd, rn, rm, idx, Q, insn, pc);
        return;
    }
    bool scalar  = BIT(insn, 28);
    bool three   = (insn & 0x5F000000) == 0x1F000000;
    bool step    = !three && (insn & 0x8F20FC00) == 0x0E20FC00;
    bool rsqrt   = step && BIT(insn, 23);
    bool neg_add = three && BIT(insn, 21);
    /* 0xB8=add, 0xBA=sub, 0xBC=nadd, 0xBE=nsub (231: dst = +-a*b +- dst) */
    uint8_t op = (uint8_t)(VFMA_ADD231 | (sub ? 4 : 0) | (neg_add ? 2 : 0));

    if (scalar) {
        x_movd_ld(&t->b, 0, VR(rn));
        x_movd_ld(&t->b, 1, velem(rm, 4, idx < 0 ? 0 : idx));
        if (!step) x_movd_ld(&t->b, 8, VR(three ? BITS(insn, 14, 10) : rd));
    } else {
        vld(t, 0, rn);
        vld(t, 1, rm);
        if (!step) vld(t, 8, rd);
    }
    if (step) {
        uint64_t k = rsqrt ? (scalar ? 0x40400000ull : 0x4040000040400000ull)
                           : (scalar ? 0x40000000ull : 0x4000000040000000ull);
        vconst(t, 8, k, !scalar && Q);
    }
    if (!scalar && idx >= 0) x_sse_rri(&t->b, 0x66, 0x70, 1, 1, (uint8_t)(0x55 * idx));
    if (!scalar && !Q) {                                             /* .2S: zero inactive upper lanes */
        x_sse_rr(&t->b, 0xF3, 0x7E, 0, 0, 0);
        x_sse_rr(&t->b, 0xF3, 0x7E, 0, 1, 1);
        if (!step) x_sse_rr(&t->b, 0xF3, 0x7E, 0, 8, 8);
    }
    if (!t->vfp_prev) vfp_constants(t);                              /* xmm5-7 preserved on all paths */

    /* Fast path when FPCR == 0 (RN, FZ=0, DN=0, no unsupported bits). */
    x_movd_ld(&t->b, 2, xm(RBX, offsetof(hao_cpu, fpcr)));
    x_sse_rr(&t->b, 0x66, 0x7E, 0, 2, RCX);
    size_t fpcr_nz = jrcxnz32(t);
    size_t resume = xb_len(&t->b);

    x_stmxcsr(&t->b, MXCSR_SLOT);
    x_vfma_rr(&t->b, op, false, !scalar, 8, 0, 1);
    if (rsqrt) {
        vconst(t, 2, scalar ? 0x3f000000ull : 0x3f0000003f000000ull, !scalar && Q);
        x_sse_rr(&t->b, scalar ? 0xF3 : 0, 0x59, 0, 8, 2);          /* mulss / mulps by 0.5f */
    }

    /* Admit active lanes iff 2 <= exp <= (rsqrt ? 252 : 254).
     * Map e = r & 0x7f800000 via t = e + 0x7f000000:
     *   exp 0,1       -> +0x7f000000..+0x7f800000  (signed > bound)
     *   exp 2..254    -> -0x80000000..-0x02000000
     *   exp 255       -> -0x01800000               (signed > bound) */
    if (scalar) x_sse_rri(&t->b, 0x66, 0x70, 2, 8, 0x00);            /* broadcast lane 0 */
    else if (!Q) x_sse_rri(&t->b, 0x66, 0x70, 2, 8, 0x44);           /* replicate lanes {0,1} */
    else P(0x6F, 2, 8);
    P(0xDB, 2, 7);                                                   /* e = r & 0x7f800000 */
    vconst(t, 3, 0x7F0000007F000000ull, true);
    P(0xFE, 2, 3);                                                   /* t = e + 0x7f000000 */
    if (rsqrt) vconst(t, 3, 0xFD000000FD000000ull, true);            /* max exp 252 */
    else x_sse_shift_ri(&t->b, 0x72, 6, 3, 1);                       /* 0xFE000000: max exp 254 */
    P(0x66, 2, 3);                                                   /* pcmpgtd: -1 iff out of range */
    x_sse_rr(&t->b, 0x66, 0xD7, 0, RCX, 2);
    size_t restore = jrcxnz32(t);

    size_t commit = xb_len(&t->b);
    /* Scalar vfma*ss/mulss already preserves xmm8[127:32] == 0; .2S needs movq to clear any -0.0. */
    if (scalar) x_movdqu_st(&t->b, VR(rd), 8);
    else vst(t, rd, 8, Q);
    size_t done = x_jmp32(&t->b);

    /* Cold path: FPCR != 0. Reject unsupported bits; if FZ=1, reject subnormal inputs. */
    x_patch32(&t->b, fpcr_nz, xb_len(&t->b));
    x_mov_ri(&t->b, RAX, 0x03c00000);
    x_sse_rr(&t->b, 0x66, 0x6E, 0, 3, RAX);
    P(0xDF, 3, 2);                                                   /* fpcr & ~0x03c00000 */
    x_sse_rr(&t->b, 0x66, 0x7E, 0, 3, RCX);
    size_t control = jrcxnz32(t);
    x_sse_shift_ri(&t->b, 0x72, 6, 2, 7);                            /* FPCR.FZ (bit 24) -> bit 31 */
    x_sse_shift_ri(&t->b, 0x72, 4, 2, 31);
    x_sse_rr(&t->b, 0x66, 0x7E, 0, 2, RCX);
    size_t has_fz = jrcxnz32(t);
    size_t back1 = x_jmp32(&t->b);
    x_patch32(&t->b, back1, resume);
    x_patch32(&t->b, has_fz, xb_len(&t->b));
    vzero(t, 4);
    vfp_subnormal(t, 0);
    vfp_subnormal(t, 1);
    if (!step) vfp_subnormal(t, 8);
    x_sse_rr(&t->b, 0x66, 0xD7, 0, RCX, 4);
    size_t fz_sub = jrcxnz32(t);
    size_t back2 = x_jmp32(&t->b);
    x_patch32(&t->b, back2, resume);

    x_patch32(&t->b, restore, xb_len(&t->b));
    P(0x6F, 3, 8); P(0xDB, 3, 6); P(0x76, 3, 5);                     /* a zero is exact, and right as it is, unless it became one now by being too small */
    P(0xDF, 3, 2);
    x_sse_rr(&t->b, 0x66, 0xD7, 0, RCX, 3);
    size_t other = jrcxnz32(t), small = vfp_newly_small(t, 2, 3);
    x_patch32(&t->b, x_jmp32(&t->b), commit);
    x_patch32(&t->b, other, xb_len(&t->b));
    x_patch32(&t->b, small, xb_len(&t->b));
    x_ldmxcsr(&t->b, MXCSR_SLOT);
    x_patch32(&t->b, control, xb_len(&t->b));
    x_patch32(&t->b, fz_sub, xb_len(&t->b));
    helper_keep_flags(t, insn, pc);
    vfp_constants(t);
    x_patch32(&t->b, done, xb_len(&t->b));
    t->vfp_consts = true;
}

static void t_vfp_fma64(tctx *t, bool sub, unsigned rd, unsigned rn, unsigned rm, int idx, uint32_t insn, uint64_t pc)
{
    bool scalar  = BIT(insn, 28);
    bool three   = (insn & 0x5F000000) == 0x1F000000;
    bool step    = !three && (insn & 0x8F20FC00) == 0x0E20FC00;
    bool rsqrt   = step && BIT(insn, 23);
    if (!(t->cpu & HAO_CPU_FMA)) {
        if (step) { helper_keep_flags(t, insn, pc); return; }
        t_vfp_fma64_sse2(t, sub, rd, rn, rm, idx, insn, pc);
        return;
    }
    bool neg_add = three && BIT(insn, 21);
    uint8_t op = (uint8_t)(VFMA_ADD231 | (sub ? 4 : 0) | (neg_add ? 2 : 0));

    if (scalar) {
        x_movq_ld(&t->b, 0, VR(rn));
        x_movq_ld(&t->b, 1, velem(rm, 8, idx < 0 ? 0 : idx));
        if (!step) x_movq_ld(&t->b, 2, VR(three ? BITS(insn, 14, 10) : rd));
    } else {
        vld(t, 0, rn);
        if (!step) vld(t, 2, rd);
        if (idx < 0) vld(t, 1, rm);
        else { x_movq_ld(&t->b, 1, velem(rm, 8, idx)); P(0x6C, 1, 1); }
    }
    if (step) vconst(t, 2, rsqrt ? 0x4008000000000000ull : 0x4000000000000000ull, !scalar);

    /* Fast path when FPCR == 0. */
    x_movd_ld(&t->b, 3, xm(RBX, offsetof(hao_cpu, fpcr)));
    x_sse_rr(&t->b, 0x66, 0x7E, 0, 3, RCX);
    size_t fpcr_nz = jrcxnz32(t);
    size_t resume = xb_len(&t->b);

    x_stmxcsr(&t->b, MXCSR_SLOT);
    x_vfma_rr(&t->b, op, true, !scalar, 2, 0, 1);
    if (rsqrt) {
        vconst(t, 3, 0x3fe0000000000000ull, !scalar);
        x_sse_rr(&t->b, scalar ? 0xF2 : 0x66, 0x59, 0, 2, 3);        /* mulsd / mulpd by 0.5 */
    }

    /* Admit active lanes iff 2 <= exp <= (rsqrt ? 2044 : 2046).
     * Pack active high dwords into all 4 dwords, extract 11-bit exp, range-check via paddd+pcmpgtd. */
    x_sse_rri(&t->b, 0x66, 0x70, 3, 2, scalar ? 0x55 : 0xDD);
    x_sse_shift_ri(&t->b, 0x72, 6, 3, 1);
    x_sse_shift_ri(&t->b, 0x72, 2, 3, 21);                           /* exp in 0..2047 */
    vconst(t, 4, 0x7FFFFFFE7FFFFFFEull, true);                       /* 0x80000000 - 2 */
    P(0xFE, 3, 4);
    vconst(t, 4, rsqrt ? 0x800007FA800007FAull : 0x800007FC800007FCull, true);
    P(0x66, 3, 4);                                                   /* pcmpgtd: -1 iff out of range */
    x_sse_rr(&t->b, 0x66, 0xD7, 0, RCX, 3);
    size_t restore = jrcxnz32(t);

    size_t commit = xb_len(&t->b);
    /* Scalar vfma*sd/mulsd already preserves xmm2[127:64] == 0. */
    x_movdqu_st(&t->b, VR(rd), 2);
    size_t done = x_jmp32(&t->b);

    /* Cold path: FPCR != 0. */
    x_patch32(&t->b, fpcr_nz, xb_len(&t->b));
    x_mov_ri(&t->b, RAX, 0x03c00000);
    x_sse_rr(&t->b, 0x66, 0x6E, 0, 4, RAX);
    P(0xDF, 4, 3);                                                   /* fpcr & ~0x03c00000 */
    x_sse_rr(&t->b, 0x66, 0x7E, 0, 4, RCX);
    size_t control = jrcxnz32(t);
    x_sse_shift_ri(&t->b, 0x72, 6, 3, 7);                            /* FPCR.FZ (bit 24) -> bit 31 */
    x_sse_shift_ri(&t->b, 0x72, 4, 3, 31);
    x_sse_rr(&t->b, 0x66, 0x7E, 0, 3, RCX);
    size_t has_fz = jrcxnz32(t);
    size_t back1 = x_jmp32(&t->b);
    x_patch32(&t->b, back1, resume);
    x_patch32(&t->b, has_fz, xb_len(&t->b));
    vfp_constants64(t);                                              /* xmm10-12 */
    vzero(t, 4);
    vfp_subnormal64(t, 0);
    vfp_subnormal64(t, 1);
    if (!step) vfp_subnormal64(t, 2);
    x_sse_rr(&t->b, 0x66, 0xD7, 0, RCX, 4);
    size_t fz_sub = jrcxnz32(t);
    size_t back2 = x_jmp32(&t->b);
    x_patch32(&t->b, back2, resume);

    x_patch32(&t->b, restore, xb_len(&t->b));
    P(0x6F, 4, 2); x_sse_shift_ri(&t->b, 0x73, 6, 4, 1); vzero(t, 5); P38(0x29, 4, 5);
    x_sse_rri(&t->b, 0x66, 0x70, 4, 4, scalar ? 0x55 : 0xDD); P(0xDF, 4, 3);
    x_sse_rr(&t->b, 0x66, 0xD7, 0, RCX, 4);
    size_t other = jrcxnz32(t);
    P(0x6F, 6, 2);                                                   /* the result, out of vfp_newly_small's way */
    size_t small = vfp_newly_small(t, 2, 3);
    P(0x6F, 2, 6);
    x_patch32(&t->b, x_jmp32(&t->b), commit);
    x_patch32(&t->b, other, xb_len(&t->b));
    x_patch32(&t->b, small, xb_len(&t->b));
    x_ldmxcsr(&t->b, MXCSR_SLOT);
    x_patch32(&t->b, control, xb_len(&t->b));
    x_patch32(&t->b, fz_sub, xb_len(&t->b));
    helper_keep_flags(t, insn, pc);
    x_patch32(&t->b, done, xb_len(&t->b));
}
