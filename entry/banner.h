// Each column contains seven pixels, least significant bit at the top.
static inline __attribute__((always_inline)) void banner(volatile unsigned *pixels, unsigned stride) {
    static const unsigned char glyphs[][5] = {
        {99,20,8,20,99}, {127,2,4,8,127}, {63,64,64,64,63}, {0},
#ifdef BLADE_CLOCK
        {1,1,127,1,1}, {38,73,73,73,50}, {62,65,65,65,34}, {0},
        {62,65,65,65,62}, {127,8,20,34,65}
#elif defined(BLADE_CPU)
        {62,65,65,65,34}, {127,9,9,9,6}, {63,64,64,64,63}, {0},
        {62,65,65,65,62}, {127,8,20,34,65}
#elif defined(BLADE_SWITCH)
        {62,65,65,65,34}, {127,9,25,41,70}, {34,65,73,73,54}, {0},
        {62,65,65,65,62}, {127,8,20,34,65}
#elif defined(BLADE_MAPS)
        {127,2,12,2,127}, {126,9,9,9,126}, {127,9,9,9,6}, {0},
        {62,65,65,65,62}, {127,8,20,34,65}
#elif defined(BLADE_TABLES)
        {127,9,9,9,6}, {1,1,127,1,1}, {0},
        {62,65,65,65,62}, {127,8,20,34,65}, {0}
#elif defined(BLADE_PLATFORM)
        {127,9,9,9,6}, {127,73,73,73,65}, {0},
        {62,65,65,65,62}, {127,8,20,34,65}, {0}
#elif defined(BLADE_IDT)
        {65,65,127,65,65}, {127,65,65,34,28}, {1,1,127,1,1}, {0},
        {62,65,65,65,62}, {127,8,20,34,65}
#else
        {31,32,64,32,31}, {38,73,73,73,50}, {1,1,127,1,1},
        {126,9,9,9,126}, {127,9,25,41,70}, {1,1,127,1,1}
#endif
    };
    for (unsigned y=0;y<40;y++) {
        for (unsigned x=0;x<256;x++) {
            unsigned col=(x-8)/4, row=(y-6)/4;
            int ink=col<60 && row<7 && col%6<5 &&
                    (glyphs[col/6][col%6] & (1u<<row));
            pixels[stride*y+x]=ink ? 0x00ffff : 0x09152b;
        }
    }
}
