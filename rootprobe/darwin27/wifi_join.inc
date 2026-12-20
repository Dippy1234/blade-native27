/*
 * Joining a network: macOS 27's request in the layout of the Wi-Fi family we have (26, 25G342). Included in watch.inc.
 * 27 left out the 4 bytes at 0x1fc (the allowed login types), so all after them is 4 bytes earlier, and it has no RSN
 * override and no signal limit. The family copied 0x38c bytes of the 0x290 it was given, and refused the join.
 *
 *   26      27
 *   0x000   0x000   up to and with the flags at 0x1d3 and the key, 0x1fc bytes
 *   0x1fc   -       allowed login types. 27 sends the one login type it chose and no list. With 0 the family takes a WPA3
 *                   request only to a network that offers WPA3 alone (IO80211BSSBeacon::isOnRSNNetwork: security & 0x48080
 *                   == 0x40000), so a WPA2/WPA3 network was never a candidate. For WPA3 it is now 0x40000100: the list
 *                   counts (bit 30), and WPA3 is in it (bit 8: security & 0x40000), so any network offering WPA3 is.
 *   0x200   0x1fc   private address, refused access points, scope id, login type extension, band, security flags
 *   0x280   -       RSN override (length 0), signal limit (not valid)
 *
 * collection_probe.wifi_join makes setASSOCIATE call this in place of IO80211Glue::sendIOUCToWcl, whose place is counted
 * from the return address. The caller wipes the key in the original; the copy is wiped here.
 */
#define BLADE_JOIN_OLD   0x38c
#define BLADE_JOIN_CALL  0xf36c6        /* from the return address back to sendIOUCToWcl */

typedef uint32_t (*blade_to_wcl_t)(void *glue, uint32_t command, uint32_t number, void *data, uint64_t size, bool *done);

__private_extern__ uint32_t blade_join_send(void *glue, uint32_t command, uint32_t number, void *data, uint64_t size, bool *done);
__attribute__((noinline, used)) __private_extern__ uint32_t
blade_join_send(void *glue, uint32_t command, uint32_t number, void *data, uint64_t size, bool *done)
{
	const blade_to_wcl_t send = (blade_to_wcl_t)((uintptr_t)__builtin_return_address(0) - BLADE_JOIN_CALL);
	const uint8_t *new = data;
	uint8_t *old;
	uint32_t result;

	if (size != BLADE_JOIN_OLD) {
		return send(glue, command, number, data, size, done);
	}
	old = kalloc_data(BLADE_JOIN_OLD, Z_WAITOK | Z_ZERO);
	if (old == NULL) {
		*done = true;
		return 0xe00002bd;              /* kIOReturnNoMemory */
	}
	memcpy(old, new, 0x1fc);
	memcpy(old + 0x200, new + 0x1fc, 0x80);
	if (*(uint32_t *)(old + 0xc) & 0x3000) {        /* WPA3 (SAE) */
		*(uint32_t *)(old + 0x1fc) = 0x40000100;
	}
	/* numbers that say what kind of login it is; no name, address or key */
	blade_say("blade-join mode %u login %u/%#x ext %#x allowed %#x key type %u length %u rsn %u flags %#x band %u security %#x refused %u scope %u\n",
	    *(uint16_t *)(old + 4), *(uint32_t *)(old + 8), *(uint32_t *)(old + 0xc), *(uint32_t *)(old + 0x270), *(uint32_t *)(old + 0x1fc),
	    *(uint32_t *)(old + 0x44), *(uint32_t *)(old + 0x40), *(uint16_t *)(old + 0xd0), *(uint32_t *)(old + 0x1d3),
	    *(uint32_t *)(old + 0x278), *(uint32_t *)(old + 0x27c), old[0x206], *(uint32_t *)(old + 0x244));
	result = send(glue, command, number, old, size, done);
	blade_say("blade-join answer %#x\n", result);
	memset_s(old, BLADE_JOIN_OLD, 0, BLADE_JOIN_OLD);
	kfree_data(old, BLADE_JOIN_OLD);
	return result;
}
