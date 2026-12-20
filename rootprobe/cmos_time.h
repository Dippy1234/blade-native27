#pragma once
// CMOS registers: seconds, minutes, hours, day, month, year, status B.
typedef unsigned char (*BladeCmosRead)(unsigned char);
static inline void blade_cmos_read(unsigned char out[7], BladeCmosRead read)
{
	static const unsigned char index[7] = {0, 2, 4, 7, 8, 9, 0x0b};
	for (int i = 0; i < 7; i++) {
		out[i] = read(index[i]);
	}
}
// Returns UTC seconds since 1970, or 0 for impossible values. Years are 2000-2099.
static inline unsigned long long blade_cmos_seconds(const unsigned char raw[7])
{
	static const unsigned short before[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
	unsigned v[6];
	unsigned pm = !(raw[6] & 2) && (raw[2] & 0x80);
	for (int i = 0; i < 6; i++) {
		unsigned b = i == 2 && !(raw[6] & 2) ? raw[i] & 0x7fu : raw[i];
		if (!(raw[6] & 4)) {
			if ((b & 15) > 9 || (b >> 4) > 9) {
				return 0;
			}
			b = (b >> 4) * 10 + (b & 15);
		}
		v[i] = b;
	}
	if (!(raw[6] & 2)) {
		if (!v[2] || v[2] > 12) {
			return 0;
		}
		v[2] = v[2] % 12 + (pm ? 12 : 0);
	}
	if (v[0] > 59 || v[1] > 59 || v[2] > 23 || !v[3] || v[3] > 31 || !v[4] || v[4] > 12 || v[5] > 99) {
		return 0;
	}
	unsigned long long days = 10957ull + v[5] * 365 + (v[5] + 3) / 4 + before[v[4] - 1] +
	    (v[4] > 2 && v[5] % 4 == 0) + v[3] - 1;
	return ((days * 24 + v[2]) * 60 + v[1]) * 60 + v[0];
}
