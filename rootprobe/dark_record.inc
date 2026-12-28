/*
 * What the laptop used while its screen was really off: a line every ten minutes and one at the end, in our own log and in macOS's
 * (log show, "blade-dark"). Only means over a minute and more: Intel's energy counters themselves stay for the administrator.
 */
extern "C" int rdmsr64_carefully(uint32_t msr, uint64_t *value);
enum : uint32_t { DARK_EACH = 600, DARK_LEAST = 60, DARK_COUNTERS = 12 };
// time, whole laptop, chip, cores, graphics, C2 C3 C6 C7 C8 C9 C10
static const uint32_t blade_dark_msr[DARK_COUNTERS] = { 0x10, 0x64d, 0x611, 0x639, 0x641, 0x60d, 0x3f8, 0x3f9, 0x3fa, 0x630, 0x631, 0x632 };
struct blade_dark_record { bool open; uint32_t seconds; uint64_t at[DARK_COUNTERS]; };

static void
blade_dark_read(uint64_t v[DARK_COUNTERS])
{
	for (uint32_t i = 0; i < DARK_COUNTERS; i++) {
		if (rdmsr64_carefully(blade_dark_msr[i], &v[i])) {
			v[i] = 0;
		}
	}
}

// Tenths of a watt: 32-bit counters in 1/2^unit joule.
static uint32_t
blade_dark_watts(uint64_t before, uint64_t now, uint32_t unit, uint32_t seconds)
{
	return seconds ? (uint32_t)(((uint64_t)(uint32_t)(now - before) * 10 >> unit) / seconds) : 0;
}

static void
blade_dark_note(blade_dark_record &r, bool off, uint32_t step)
{
	if (!r.open) {
		if (off) {
			r.open = true;
			r.seconds = 0;
			blade_dark_read(r.at);
		}
		return;
	}
	r.seconds += step;
	if (off && r.seconds < DARK_EACH) {
		return;
	}
	uint64_t now[DARK_COUNTERS], unit = 0;
	blade_dark_read(now);
	if (r.seconds >= DARK_LEAST && !rdmsr64_carefully(0x606, &unit)) {
		uint32_t w[4], c[7];
		const uint64_t time = now[0] - r.at[0];
		char line[200];
		for (uint32_t i = 0; i < 4; i++) {
			w[i] = blade_dark_watts(r.at[1 + i], now[1 + i], (uint32_t)(unit >> 8) & 31, r.seconds);
		}
		for (uint32_t i = 0; i < 7; i++) {
			c[i] = time ? (uint32_t)((now[5 + i] - r.at[5 + i]) * 100 / time) : 0;
		}
		snprintf(line, sizeof(line), "blade-dark: %u s, laptop %u.%u W, chip %u.%u, cores %u.%u, graphics %u.%u, C2 %u C3 %u C6 %u C7 %u C8 %u C9 %u C10 %u%s\n",
		    r.seconds, w[0] / 10, w[0] % 10, w[1] / 10, w[1] % 10, w[2] / 10, w[2] % 10, w[3] / 10, w[3] % 10,
		    c[0], c[1], c[2], c[3], c[4], c[5], c[6], off ? "" : ", end");
		blade_say("%s", line);
		IOLog("%s", line);
	}
	r.open = off;
	r.seconds = 0;
	memcpy(r.at, now, sizeof(now));
}
