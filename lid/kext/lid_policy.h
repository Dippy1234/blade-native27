// What a reading of the lid switch means. Closed counts only after open has been seen once: a switch that always reads closed changes nothing.
#pragma once
enum LidNews { kLidSame, kLidClosed, kLidOpened };
struct LidPolicy { bool known, seenOpen, open; };

static inline LidNews lidLook(LidPolicy *p, bool open)
{
	const bool before = p->open, known = p->known;
	p->known = true;
	p->open = open;
	if (open) {
		const bool closedBefore = known && !before && p->seenOpen;
		p->seenOpen = true;
		return closedBefore ? kLidOpened : kLidSame;
	}
	return known && before ? kLidClosed : kLidSame;
}
