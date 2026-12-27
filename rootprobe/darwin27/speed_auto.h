/*
 * Which speed the processor may run at, decided four times a second. Everyday 3.3 GHz; 3.8 GHz while foreground programs keep two processors
 * busy; never fast on the battery, nor when hot. Not 4.3: four busy processors are at 85 degrees within a quarter of a second then, and the
 * first version went up and down every 4 s (27 Dec). The heat is the average of about 4 s, peaks are normal. Measured 27 Dec 2026, all cores: 3.3 GHz 26 W, 3.8 37 W, 4.3 54 W. No kernel types here: tests/test_speed.py.
 */
#define BLADE_SPEED_EVERYDAY 33128
#define BLADE_SPEED_FAST 38128

struct blade_speed_auto {
	unsigned heavy, calm;                   /* quarter seconds */
	unsigned heat;                          /* the average, 16 to the degree */
	bool fast, hot;
};

static int
blade_speed_step(struct blade_speed_auto *s, unsigned busy, unsigned degrees, bool charger)
{
	s->heat = s->heat ? s->heat - s->heat / 16 + degrees : degrees * 16;
	s->hot = degrees == 0 || s->heat > (s->hot ? 76 : 86) * 16;      /* 0: the heat is not known */
	if (!charger || s->hot) {
		s->heavy = s->calm = 0;
		s->fast = false;
		return BLADE_SPEED_EVERYDAY;
	}
	if (!s->fast) {
		s->heavy = busy >= 2 ? s->heavy + 1 : s->heavy > 2 ? s->heavy - 2 : 0;
		if (s->heavy >= 16) {           /* 4 s */
			s->fast = true;
			s->calm = 0;
		}
	} else {
		s->calm = busy < 2 ? s->calm + 1 : s->calm > 2 ? s->calm - 2 : 0;
		if (s->calm >= 32) {            /* 8 s */
			s->fast = false;
			s->heavy = 0;
		}
	}
	return s->fast ? BLADE_SPEED_FAST : BLADE_SPEED_EVERYDAY;
}
