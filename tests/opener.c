// opener CACHE-FILE...: where rootprobe/darwin27/opener.h would change library caches. Reads only; the change is made to a copy of the page.
#include "../rootprobe/darwin27/opener.h"
#include <fcntl.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
int main(int argc, char **v)
{
	static uint8_t b[1 << 24]; int all = 0; uint64_t pages = 0; double spent = 0;
	for (int a = 1; a < argc; a++) {
		const int f = open(v[a], O_RDONLY); if (f < 0) return 2; long n; uint64_t at = 0;
		while ((n = read(f, b, sizeof b)) > 0) { const clock_t t = clock(); for (long p = 0; p + 4096 <= n; p += 4096, pages++) { for (int k = 0; k < 4; k++) { static const int one[4] = {1, 100, 10000, 1000000}; const int i = k == 0 ? blade_opener_page(b + p, 4096) : k == 1 ? blade_search_page(b + p, 4096) : blade_absent_page(b + p, 4096, k - 2); if (i >= 0) { printf("%d %s %#llx\n", k, v[a], (unsigned long long)(at + p + i)); all += one[k]; } } } spent += clock() - t; at += n; }
		close(f);
	}
	printf("found %d (all four: 1010101), %.2f microseconds a page\n", all, spent / CLOCKS_PER_SEC * 1e6 / pages); return all != 1010101;
}
