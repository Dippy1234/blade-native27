/* Instructions of picture, video, font, 3D and checksum code that went to the interpreter one at a time (counted over
 * Rhino, Affinity, Bambu Studio, Geekbench and Electron). Included by jit.c behind its SIMD helpers. None of them
 * writes the host's flags unless it says so (fl_clobber). */

/* SMULL SMLAL SMLSL UMULL UMLAL UMLSL (2), by element: 0 Q U 01111 size L M Rm op H 0 Rn Rd */
static bool t_mull_element(tctx *t, uint32_t i)
{
    unsigned size = BITS(i, 23, 22), op = BITS(i, 15, 12), U = BIT(i, 29), Q = BIT(i, 30), rd = BITS(i, 4, 0);
    if ((size != 1 && size != 2) || (op != 2 && op != 6 && op != 10)) return false;
    unsigned rm = BITS(i, 19, 16), idx = BIT(i, 11) << 1 | BIT(i, 21);
    if (size == 1) idx = idx << 1 | BIT(i, 20); else rm |= BIT(i, 20) << 4;
    vld(t, 0, BITS(i, 9, 5)); vld(t, 1, rm);
    if (size == 1) {
        if (idx >= 4) x_sse_shift_ri(&t->b, 0x73, 3, 1, 8);
        x_sse_rri(&t->b, 0xF2, 0x70, 1, 1, (uint8_t)(0x55 * (idx & 3)));
        P(0x6C, 1, 1);
        P(0x6F, 2, 0); P(0xD5, 0, 1); P(U ? 0xE4 : 0xE5, 2, 1);  /* the products' low and high halves */
        P(Q ? 0x69 : 0x61, 0, 2);
    } else {
        x_sse_rri(&t->b, 0x66, 0x70, 1, 1, (uint8_t)(0x55 * idx));
        x_sse_rri(&t->b, 0x66, 0x70, 0, 0, Q ? 0xFA : 0x50);
        if (U) P(0xF4, 0, 1); else P38(0x28, 0, 1);
    }
    if (op != 10) { vld(t, 1, rd); P(op == 6 ? psub[size + 1] : padd[size + 1], 1, 0); P(0x6F, 0, 1); }
    vst(t, rd, 0, 1);
    return true;
}

/* SMAXP UMAXP SMINP UMINP: the even lanes of Vm:Vn against the odd ones */
static bool t_pair_maxmin(tctx *t, uint32_t i)
{
    static const uint8_t o[2][2][3] = {{{0x3C, 0xEE, 0x3D}, {0xDE, 0x3E, 0x3F}}, {{0x38, 0xEA, 0x39}, {0xDA, 0x3A, 0x3B}}};
    unsigned Q = BIT(i, 30), U = BIT(i, 29), size = BITS(i, 23, 22), min = BIT(i, 11);
    if (size == 3) return false;
    vld(t, 0, BITS(i, 9, 5)); vld(t, 1, BITS(i, 20, 16));
    if (!Q) { P(0x6C, 0, 1); P(0x6F, 1, 0); }
    P(0x6F, 2, 0);
    if (size == 2) {
        x_sse_rri(&t->b, 0, 0xC6, 0, 1, 0x88); x_sse_rri(&t->b, 0, 0xC6, 2, 1, 0xDD);
    } else {
        uint8_t grp = size ? 0x72 : 0x71, by = size ? 16 : 8, pack = size ? 0x6B : 0x63;
        P(0x6F, 3, 1);
        x_sse_shift_ri(&t->b, grp, 6, 0, by); x_sse_shift_ri(&t->b, grp, 4, 0, by);
        x_sse_shift_ri(&t->b, grp, 6, 1, by); x_sse_shift_ri(&t->b, grp, 4, 1, by);
        P(pack, 0, 1);                                           /* sign-extended: nothing saturates */
        x_sse_shift_ri(&t->b, grp, 4, 2, by); x_sse_shift_ri(&t->b, grp, 4, 3, by);
        P(pack, 2, 3);
    }
    uint8_t x = o[min][U][size];
    if (size == (U ? 0u : 1u)) P(x, 0, 2); else P38(x, 0, 2);
    vst(t, BITS(i, 4, 0), 0, (int)Q);
    return true;
}

/* xmm0 = the words of xmm0 shifted by the signed low bytes of xmm1's words: left by a product with 2^n, right by the
 * high half of a product with 2^(16 - n). An index outside 0..15 gives the factor 0. Scratch xmm2-xmm4, xmm8, xmm9. */
static void vshift_words(tctx *t, unsigned U)
{
    vconst(t, 9, 0x00ff00ff00ff00ffull, true);
    P(0xDB, 1, 9);
    P(0x6F, 2, 1); x_sse_shift_ri(&t->b, 0x71, 6, 2, 8); P(0xEB, 1, 2);   /* the count in both bytes */
    P(0x6F, 8, 2); x_sse_shift_ri(&t->b, 0x71, 4, 8, 15);        /* xmm8: count < 0 */
    if (!U) { P(0x6F, 9, 0); x_sse_shift_ri(&t->b, 0x71, 4, 9, 15); }      /* xmm9: the sign */
    P(0x6F, 4, 0);
    if (!U) P(0xEF, 4, 9);
    for (int right = 0; right < 2; right++) {
        P(0x6F, 3, 1);
        if (right) { vconst(t, 2, 0x1010101010101010ull, true); P(0xFC, 3, 2); }
        vconst(t, 2, 0x7070707070707070ull, true); P(0xDC, 3, 2);
        if (right) P(0x6F, 1, 3);
        vconst(t, 2, 0x8040201008040201ull, false);              /* 2^n for n = 0..7, then zeros */
        P38(0x00, 2, 3);
        x_sse_shift_ri(&t->b, 0x71, 6, 2, 8); x_sse_shift_ri(&t->b, 0x71, 2, 2, 8);
        if (!right) {                                            /* keep the index: xmm3 still holds it */
            x_mov_ri(&t->b, RAX, 0x8040201008040201ull);
            x_sse_rr(&t->b, 0x66, 0x6E, 1, 10, RAX); x_sse_shift_ri(&t->b, 0x73, 7, 10, 8);
            P(0x6F, 11, 10); P38(0x00, 11, 3);
        } else { P(0x6F, 11, 10); P38(0x00, 11, 1); }
        x_sse_shift_ri(&t->b, 0x71, 2, 11, 8); x_sse_shift_ri(&t->b, 0x71, 6, 11, 8);
        P(0xEB, 2, 11);
        if (!right) P(0xD5, 0, 2);
        else {
            P(0xE4, 4, 2);
            if (!U) P(0xEF, 4, 9);
            P(0xDB, 4, 8);
        }
    }
    P(0xEB, 0, 4);
}
/* SSHL USHL, bytes and words */
static bool t_shift_small(tctx *t, uint32_t i)
{
    unsigned Q = BIT(i, 30), U = BIT(i, 29), size = BITS(i, 23, 22), rn = BITS(i, 9, 5), rm = BITS(i, 20, 16), rd = BITS(i, 4, 0);
    if (size == 1) {
        vld(t, 0, rn); vld(t, 1, rm);
        vshift_words(t, U);
        vst(t, rd, 0, (int)Q);
        return true;
    }
    if (size) return false;
    for (int half = 0; half <= (int)Q; half++) {
        vld(t, 0, rn); vld(t, 1, rm);
        vwiden(t, 0, 0, U, (unsigned)half); vwiden(t, 1, 0, 1, (unsigned)half);
        vshift_words(t, U);
        vconst(t, 1, 0x00ff00ff00ff00ffull, true); P(0xDB, 0, 1);
        if (!half && Q) P(0x6F, 12, 0);
    }
    if (Q) { P(0x67, 12, 0); P(0x6F, 0, 12); } else P(0x67, 0, 0);
    vst(t, rd, 0, (int)Q);
    return true;
}
/* SRSHL URSHL, dwords: with s = -count, x >> (s - 1) = q, and the result q / 2 + q % 2 loses no carry */
static bool t_round_shift(tctx *t, uint32_t i)
{
    unsigned Q = BIT(i, 30), U = BIT(i, 29), rn = BITS(i, 9, 5), rm = BITS(i, 20, 16);
    if (BITS(i, 23, 22) != 2) return false;
    vzero(t, 8); vones(t, 9); vconst(t, 10, 1, false);
    for (int lane = 0; lane < (Q ? 4 : 2); lane++) {
        x_movd_ld(&t->b, 0, velem(rn, 4, lane));
        x_movs_ld(&t->b, 1, 1, RAX, velem(rm, 4, lane));
        x_sse_rr(&t->b, 0x66, 0x6E, 1, 1, RAX);
        P(0x6F, 4, 0); P(0xF2, 4, 1);                            /* left candidate */
        vzero(t, 3); P38(0x37, 3, 1);                            /* count < 0 */
        P(0x6F, 2, 9); P(0xFB, 2, 1);                            /* -1 - count */
        P(U ? 0xD2 : 0xE2, 0, 2);
        P(0x6F, 2, 0); P(0xDB, 2, 10);
        x_sse_shift_ri(&t->b, 0x72, U ? 2 : 4, 0, 1); P(0xFE, 0, 2);
        P(0xDB, 0, 3); P(0xDF, 3, 4); P(0xEB, 0, 3);
        x_sse_rr(&t->b, 0xF3, 0x7E, 0, 0, 0);
        vconst(t, 1, 0xffffffffull, false); P(0xDB, 0, 1);
        if (lane) x_sse_shift_ri(&t->b, 0x73, 7, 0, (uint8_t)(lane * 4));
        P(0xEB, 8, 0);
    }
    vst(t, BITS(i, 4, 0), 8, (int)Q);
    return true;
}

/* FMAX FMIN FMAXNM FMINNM .2D, as t_vfp32 does it for single precision */
static bool t_maxmin64(tctx *t, uint32_t i, uint64_t pc)
{
    unsigned min = BIT(i, 23);
    if (!BIT(i, 30)) return false;
    vld(t, 0, BITS(i, 9, 5)); vld(t, 1, BITS(i, 20, 16));
    vfp_constants64(t); vzero(t, 4); vfp_special64(t, 0); vfp_special64(t, 1);
    x_sse_rr(&t->b, 0x66, 0xD7, 0, RCX, 4);
    size_t decline = jrcxnz32(t);
    P(0x6F, 2, 0); P(min ? 0x5D : 0x5F, 2, 1);
    P(0x6F, 3, 0); P(0xDB, 3, 10); P38(0x29, 3, 12);
    P(0x6F, 8, 1); P(0xDB, 8, 10); P38(0x29, 8, 12); P(0xDB, 3, 8);        /* both zero */
    P(0x6F, 8, 0); P(min ? 0xEB : 0xDB, 8, 1);
    P(0xDB, 8, 3); P(0xDF, 3, 2); P(0xEB, 3, 8);
    vst(t, BITS(i, 4, 0), 3, 1);
    size_t done = x_jmp32(&t->b);
    x_patch32(&t->b, decline, xb_len(&t->b)); helper_keep_flags(t, i, pc);
    x_patch32(&t->b, done, xb_len(&t->b));
    return true;
}

/* SCVTF UCVTF, single or double from Wn or Xn with fraction bits, and SCVTF UCVTF .2S .4S with fraction bits. The
 * conversion rounds once, as for no fraction bits; dividing by 2^n (n <= 64) then is exact. */
static uint64_t two_to_minus(int n, bool dbl) { return dbl ? (uint64_t)(1023 - n) << 52 : (uint64_t)(127 - n) << 23; }
static bool t_fixed_scalar(tctx *t, uint32_t i, uint64_t pc)
{
    bool sf = BIT(i, 31), U = BIT(i, 16), dbl = BIT(i, 22);
    unsigned rn = BITS(i, 9, 5), rd = BITS(i, 4, 0);
    int n = 64 - (int)BITS(i, 15, 10);
    if (BIT(i, 23) || (!sf && n > 32)) return false;
    size_t big = 0;
    if (sf && U) fl_clobber(t);
    if (rn == 31) x_mov_ri(&t->b, RAX, 0);
    else if (!sf && !U) x_movs_ld(&t->b, 4, 1, RAX, XR(rn));
    else x_mov_ld(&t->b, sf ? 8 : 4, RAX, XR(rn));
    if (sf && U) { x_test_rr(&t->b, 1, RAX, RAX); big = x_jcc32(&t->b, XCC_S); }
    vzero(t, 0);
    x_sse_rr(&t->b, dbl ? 0xF2 : 0xF3, 0x2A, 1, 0, RAX);
    vconst(t, 1, two_to_minus(n, dbl), false);
    x_sse_rr(&t->b, dbl ? 0xF2 : 0xF3, 0x59, 0, 0, 1);
    fp_store(t, rd, 0);
    if (sf && U) {
        size_t done = x_jmp32(&t->b);
        x_patch32(&t->b, big, xb_len(&t->b));
        helper(t, i, pc, true);
        if (!t->dry) st_helper--;
        x_patch32(&t->b, done, xb_len(&t->b));
    }
    return true;
}
static bool t_fixed_vector(tctx *t, uint32_t i, uint64_t pc)
{
    unsigned Q = BIT(i, 30), U = BIT(i, 29);
    if (BITS(i, 22, 21) != 1) return false;                      /* single precision */
    int n = 64 - (int)BITS(i, 21, 16);
    size_t slow = 0;
    if (U) fl_clobber(t);
    if (Q) vld(t, 0, BITS(i, 9, 5)); else x_movq_ld(&t->b, 0, VR(BITS(i, 9, 5)));
    if (U) {
        x_sse_rr(&t->b, 0, 0x50, 0, RAX, 0);
        x_test_rr(&t->b, 0, RAX, RAX);
        slow = x_jcc32(&t->b, XCC_NE);
    }
    x_sse_rr(&t->b, 0, 0x5B, 0, 0, 0);
    vconst(t, 1, two_to_minus(n, false) * 0x0000000100000001ull, true);
    x_sse_rr(&t->b, 0, 0x59, 0, 0, 1);
    fp_store(t, BITS(i, 4, 0), 0);
    if (U) {
        size_t done = x_jmp32(&t->b);
        x_patch32(&t->b, slow, xb_len(&t->b));
        helper(t, i, pc, true);
        if (!t->dry) st_helper--;
        x_patch32(&t->b, done, xb_len(&t->b));
    }
    return true;
}

/* LD2-LD4, ST2-ST4 of one lane, LD2R-LD4R. Every element is read before a register is written. */
static bool t_lane_structures(tctx *t, uint32_t i)
{
    unsigned Q = BIT(i, 30), L = BIT(i, 22), post = BIT(i, 23), rm = BITS(i, 20, 16), rn = BITS(i, 9, 5), rt = BITS(i, 4, 0);
    unsigned opc = BITS(i, 15, 13), S = BIT(i, 12), size = BITS(i, 11, 10);
    int regs = (int)((opc & 1) << 1 | BIT(i, 21)) + 1, es, idx = 0;
    bool all = opc >> 1 == 3;
    if (regs == 1 || (!post && rm)) return false;
    switch (opc >> 1) {
    case 0: es = 1; idx = (int)(Q << 3 | S << 2 | size); break;
    case 1: if (size & 1) return false; es = 2; idx = (int)(Q << 2 | S << 1 | size >> 1); break;
    case 2:
        if (size == 0) { es = 4; idx = (int)(Q << 1 | S); }
        else if (size == 1 && !S) { es = 8; idx = (int)Q; }
        else return false;
        break;
    default: if (!L || S || (size == 3 && !Q)) return false; es = 1 << size; break;
    }
    ldx(t, RDX, rn, 1, true);
    if (L) {
        for (int r = regs - 1; r >= 0; r--) {
            x_mov_ld(&t->b, es, RAX, xm(RDX, r * es));
            if (all) { vdup_rax(t, es, (int)Q); if (r) P(0x6F, r, 0); }
            else x_sse_rr(&t->b, 0x66, 0x6E, 1, r, RAX);
        }
        for (int r = 0; r < regs; r++) {
            unsigned v = (rt + (unsigned)r) & 31;
            if (all) x_movdqu_st(&t->b, VR(v), r);
            else { x_sse_rr(&t->b, 0x66, 0x7E, 1, r, RAX); x_mov_st(&t->b, es, velem(v, es, idx), RAX); }
        }
    } else for (int r = 0; r < regs; r++) {
        x_mov_ld(&t->b, es, RAX, velem((rt + (unsigned)r) & 31, es, idx));
        x_mov_st(&t->b, es, xm(RDX, r * es), RAX);
    }
    if (post) {
        if (rm == 31) x_lea(&t->b, 1, RAX, xm(RDX, regs * es));
        else { x_mov_ld(&t->b, 8, RAX, XR(rm)); x_lea(&t->b, 1, RAX, xmi(RDX, RAX, 1, 0)); }
        stx(t, rn, RAX, true);
    }
    return true;
}

/* CRC32B H W X (the polynomial of zip and Ethernet; x86's crc32 has the other one). With the value in the top bits of
 * 64: q = low half of value * P^-1, and the high half of q * P is the remainder (P bit-reflected, 33 bits). */
static bool t_crc32_zip(tctx *t, uint32_t i)
{
    unsigned rm = BITS(i, 20, 16), rn = BITS(i, 9, 5), rd = BITS(i, 4, 0);
    int bits = 8 << BITS(i, 11, 10);
    if (!(t->cpu & HAO_CPU_PCLMUL) || (bits == 64) != (int)BIT(i, 31)) return false;
    if (rn == 31) vzero(t, 0); else x_movd_ld(&t->b, 0, XR(rn));
    if (bits < 32) P(0x6F, 2, 0);
    if (rm != 31) {
        x_mov_ld(&t->b, bits / 8, RAX, XR(rm));
        x_sse_rr(&t->b, 0x66, 0x6E, 1, 1, RAX);
        P(0xEF, 0, 1);
    }
    if (bits < 64) x_sse_shift_ri(&t->b, 0x73, 6, 0, (uint8_t)(64 - bits));
    vconst(t, 1, 0xB4E5B025F7011641ull, false); x_sse3a_rri(&t->b, 0x44, 0, 1, 0);
    vconst(t, 1, 0x1DB710641ull, false); x_sse3a_rri(&t->b, 0x44, 0, 1, 0);
    x_sse_shift_ri(&t->b, 0x73, 3, 0, 8);
    if (bits < 32) { x_sse_shift_ri(&t->b, 0x72, 2, 2, (uint8_t)bits); P(0xEF, 0, 2); }
    x_sse_rr(&t->b, 0x66, 0x7E, 0, 0, RAX);
    stx(t, rd, RAX, false);
    return true;
}

/* the ones among 0x0E/0x0F, 0x2E/0x2F, ...: called before the older groups */
static bool t_lanes(tctx *t, uint32_t i, uint64_t pc)
{
    if ((i & 0x9F000400) == 0x0F000000) return t_mull_element(t, i);
    if ((i & 0x9F20F400) == 0x0E20A400 && (i & 0xBFE0FC00) != 0x2E20A400) return t_pair_maxmin(t, i);
    if ((i & 0x9F20FC00) == 0x0E204400) return BITS(i, 23, 22) < 2 && t_shift_small(t, i);
    if ((i & 0x9F20FC00) == 0x0E205400) return t_round_shift(t, i);
    if ((i & 0xBF60FC00) == 0x0E60F400 || (i & 0xBF60FC00) == 0x0E60C400) return t_maxmin64(t, i, pc);
    if ((i & 0x9F80FC00) == 0x0F00E400 && BITS(i, 22, 19)) return t_fixed_vector(t, i, pc);
    return false;
}
