#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <libkern/OSCacheControl.h>

typedef uint64_t U;

extern U br(U,U), cc(U), ix(U*,U), pair(U,U,U);
extern U atom(unsigned*,unsigned);
extern void vec(void*,void*);
extern void *checked(void*,const void*,size_t,size_t)
    __asm__("___memcpy_chk");

__asm__(".text\n.p2align 2\n"

/* 1. Conditional exits and NZCV preservation. */
"_br: cmp x0,#0\n"
" cbnz x0,1f\n"
" tbnz x1,#63,2f\n"
" mov w0,#3\n"
" ret\n"
"1: cset w0,ne\n"
" ret\n"
"2: cset w0,eq\n"
" ret\n"

/* 2. CMP, carry, signed comparison and CSET. */
"_cc: mov x1,x0\n"
" cmp w1,#0\n"
" cset w2,hs\n"
" cmp x1,x2\n"
" cset x3,lt\n"
" orr x0,x3,x2,lsl #1\n"
" ret\n"

/* 3. Indexed addressing using an existing cached index. */
"_ix: mov x2,x1\n"
" ldr x3,[x0,x2,lsl #3]\n"
" ldr q0,[x0,x2,lsl #4]\n"
" mov x4,v0.d[0]\n"
" mov w5,#-1\n"
" ldr x5,[x0,w5,sxtw #3]\n"
" ldr x0,[x0,w2,uxtw #3]\n"
" add x0,x0,x3\n"
" add x0,x0,x4\n"
" add x0,x0,x5\n"
" ret\n"

/* 4. Two conditional branches with a common successor. */
"_pair: cmp x2,#9\n"
" cbnz x0,1f\n"
" tbz w1,#31,1f\n"
" mov w0,#2\n"
" ret\n"
"1: cset w0,eq\n"
" ret\n"

/* 9. Atomic operation with discarded result. */
"_atom: cmp w1,#1\n"
" stsetl w1,[x0]\n"
" cset w0,eq\n"
" ret\n"

/* 10. Pairwise signed minima with overlapping destination. */
"_vec: ldr q0,[x0]\n"
" ldr q1,[x1]\n"
" sminp v0.8b,v0.8b,v1.8b\n"
" str q0,[x0]\n"
" ret\n"
);

static int cmp(const void *a, const void *b)
{
    return *(const int *)a - *(const int *)b;
}

static int cmp2(const void *a, const void *b)
{
    volatile int x = cmp(b,a);
    return x;
}

int main(void)
{
    /* 1 */
    assert(br(1,0) == 1);
    assert(br(0,1ULL<<63) == 1);
    assert(br(0,0) == 3);

    /* 2 */
    assert(cc(0) == 3);
    assert(cc(1) == 2);
    assert(cc(1ULL<<63) == 3);
    assert(cc(~0ULL) == 3);

    /* 3 */
    U a[] = {0,1,2,3,4,5};
    assert(ix(a+2,1) == 11);

    /* 4 */
    assert(pair(0,1u<<31,8) == 2);
    assert(pair(0,0,9) == 1);
    assert(pair(1,0,8) == 0);

    /* 5. Native import with byte-only arguments. */
    char s[8];
    assert(checked(s,"abc",4,8) == s);
    assert(!memcmp(s,"abc",4));

    /* 6. Native code calling ARM callbacks. */
    int v[] = {3,1,2};
    qsort(v,3,sizeof *v,cmp);
    assert(v[0] == 1 && v[1] == 2 && v[2] == 3);

    qsort(v,3,sizeof *v,cmp2);
    assert(v[0] == 3 && v[1] == 2 && v[2] == 1);

    /* 7. Multiple imports from the same native library. */
    assert(strlen(strcpy(s,"hao")) == 3);
    assert(strchr(s,'a') == s+1);

    /* 9 */
    unsigned w = 2;
    assert(atom(&w,1) == 1 && w == 3);

    /* 10 */
    signed char x[16] = {-1,0,4,-3,1,2,-128,127,9};
    signed char y[16] = {7,6,5,4,3,2,1,0};
    signed char want[16] = {-1,-3,1,-128,6,4,2,0};
    vec(x,y);
    assert(!memcmp(x,want,16));

    /* 8. Same-address generated-code replacement. */
    size_t n = getpagesize();
    uint32_t *p = mmap(NULL,n,PROT_READ|PROT_WRITE,
                       MAP_PRIVATE|MAP_ANON,-1,0);
    if (p == MAP_FAILED) return 77;

    for (int i=1; i<=2; i++) {
        if (i == 2 && mprotect(p,n,PROT_READ|PROT_WRITE))
            return 77;

        for (int j=0; j<15; j++)
            p[j] = 0x14000001;  /* B .+4 */

        p[15] = 0x52800000u | (i<<5); /* MOV W0,#i */
        p[16] = 0xd65f03c0;           /* RET */

        if (mprotect(p,n,PROT_READ|PROT_EXEC))
            return 77;

        sys_icache_invalidate(p,68);

        for (int j=0; j<100; j++)
            assert(((int (*)(void))p)() == i);
    }

    munmap(p,n);
    return 0;
}
