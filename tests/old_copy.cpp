// converts each file named after the first word, writes it to that folder; "same" when nothing changed
#include "../metal/old_copy.h"
#include <cstdio>
#include <fstream>
#include <iterator>
int main(int c, char **v) {
    for (int i = 2; i < c; i++) {
        std::ifstream f(v[i], std::ios::binary); std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), {}); auto was = d;
        int k = blade_old_copy::fix(d.data(), d.size());
        if (!k && d != was) return 1;
        printf("%s %d\n", k ? "changed" : "same", i);
        if (k) std::ofstream(std::string(v[1]) + "/" + std::to_string(i), std::ios::binary).write((char *)d.data(), (std::streamsize)d.size());
        // damaged files: any answer, but no crash and nothing outside the file (the address sanitizer watches)
        for (size_t at = 0; k && at < was.size(); at += 97) { auto x = was; x[at] ^= 0x5a; blade_old_copy::fix(x.data(), x.size()); }
        for (size_t n = 0; k && n < was.size(); n += 331) { std::vector<uint8_t> x(was.begin(), was.begin() + (long)n); x.shrink_to_fit(); blade_old_copy::fix(x.data(), x.size()); }
    }
}
