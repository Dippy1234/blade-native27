// Runs rootprobe/blade_dsdt.h on a DSDT file behind made-up RSDP, XSDT and FADT tables.
#include "../rootprobe/blade_dsdt.h"
#include <stdio.h>
#include <string.h>
#include <vector>
static std::vector<uint8_t> ram(0x200000);
static int writes;
static void put(size_t at, uint64_t v, int n) { for (int i = 0; i < n; i++) ram[at + i] = v >> (8 * i); }
static void seal(size_t at, uint32_t n) { put(at + 4, n, 4); ram[at + 9] = 0; uint8_t s = 0; for (uint32_t i = 0; i < n; i++) s += ram[at + i]; ram[at + 9] = -s; }
int main(int, char **argv)
{
	FILE *f = fopen(argv[1], "rb");
	size_t n = fread(&ram[0x10000], 1, 0x100000, f);
	std::vector<uint8_t> before(ram.begin() + 0x10000, ram.begin() + 0x10000 + n);
	memcpy(&ram[0x1000], "RSD PTR ", 8); ram[0x100f] = 2; put(0x1018, 0x2000, 8);
	memcpy(&ram[0x2000], "XSDT", 4); put(0x2024, 0x4000, 8); put(0x202c, 0x3000, 8); seal(0x2000, 52);
	memcpy(&ram[0x3000], "FACP", 4); put(0x3000 + 140, 0x10000, 8); seal(0x3000, 276);
	memcpy(&ram[0x4000], "APIC", 4); seal(0x4000, 44);
	BladeMemory m = {[](uint64_t a) -> uint8_t { return ram.at(a); }, [](uint64_t a, uint8_t v) { ram.at(a) = v; writes++; }};
	for (int round = 0; round < 2; round++) {
		const char *problem = blade_list_trackpad(m, 0x1000);
		printf("%s; writes %d; changed", problem ? problem : "ok", writes);
		for (size_t i = 0; i < n; i++) if (ram[0x10000 + i] != before[i]) printf(" %zu:%02x>%02x", i, before[i], ram[0x10000 + i]);
		printf("\n");
	}
	ram[0x10000 + 5000] ^= 1;
	printf("damaged: %s\n", blade_list_trackpad(m, 0x1000));
}
