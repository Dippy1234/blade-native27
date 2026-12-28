/*
 * Which speed the processor may run at, decided four times a second. Everyday 3.3 GHz; 3.8 GHz while foreground programs keep two processors
 * busy; never fast on the battery, nor when hot. Not 4.3 for long: four busy processors are at 85 degrees within a quarter of a second then, and the
 * first version went up and down every 4 s (27 Dec). The heat is the average of about 4 s, peaks are normal. Measured 27 Dec 2026, all cores: 3.3 GHz 26 W, 3.8 37 W, 4.3 54 W. No kernel types here: tests/test_speed.py.
 */
#define BLADE_SPEED_EVERYDAY 33128
#define BLADE_SPEED_FAST 38128
/* Something moves on the screen (a window is dragged): one processor's speed decides how many pictures it gets. 28 Dec 2026, 1600x1067: 3.3 GHz 55 a
 * second, 3.8 61, 4.3 67, 4.8 67. At once, but for 20 s at most until the picture has stood still for a second: a game or a film does not run hot. */
#define BLADE_SPEED_MOVING 43128
enum { BLADE_MOVING_PICTURES = 8, BLADE_MOVING_MOST = 80, BLADE_MOVING_REST = 4 };      /* in a quarter second; quarter seconds */

struct blade_speed_auto {
	unsigned heavy, calm;                   /* quarter seconds */
	unsigned heat;                          /* the average, 16 to the degree */
	unsigned moving, moved, still;          /* quarter seconds */
	bool fast, hot, burst;
};

static int
blade_speed_step(struct blade_speed_auto *s, unsigned busy, unsigned degrees, bool charger, unsigned pictures)
{
	s->heat = s->heat ? s->heat - s->heat / 16 + degrees : degrees * 16;
	s->hot = degrees == 0 || s->heat > (s->hot ? 76 : 86) * 16;      /* 0: the heat is not known */
	if (!charger || s->hot) {
		s->heavy = s->calm = s->moving = 0;
		s->fast = s->burst = false;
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
	s->still = pictures < BLADE_MOVING_PICTURES ? s->still + 1 : 0;
	if (s->still >= BLADE_MOVING_REST) {
		s->moved = 0;
	}
	/* Who is busy is seen for an instant only: during one drag two processors, then one, then two. It begins with two such looks (one missed between
	 * them is allowed) and ends when the picture stands still or 1.5 s without a second busy processor. */
	if (pictures < BLADE_MOVING_PICTURES) {
		s->moving = s->moving > 3 ? s->moving - 3 : 0;
	} else if (busy >= 2) {
		s->moving = s->burst || s->moving >= 1 ? 6 : 2;
	} else {
		s->moving -= s->moving > 0;
	}
	s->burst = s->moved < BLADE_MOVING_MOST && (s->burst ? s->moving > 0 : s->moving > 2);
	if (s->burst) {
		s->moved++;
		return BLADE_SPEED_MOVING;
	}
	return s->fast ? BLADE_SPEED_FAST : BLADE_SPEED_EVERYDAY;
}
