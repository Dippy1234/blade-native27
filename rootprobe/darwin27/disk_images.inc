/*
 * macOS 27.3.1's disk image programs on the 25G342 Intel AppleDiskImages2 kext. The kext speaks version 9 and refuses
 * any other; 27.3.1 sends 11. Without this no disk image opens there, nor the memory disk Setup Assistant starts with.
 *
 * Both programs of 27.2.1 (9) and 27.3.1 (11) were compared: what goes to the kext on creating a device (0x840 bytes) and
 * on connecting to it (0x440), the commands in shared memory, the wake-up message and the completion are the same. 11
 * adds "persistent attach", which keeps a device alive while its helper program is started again: flag 4 of the new device
 * and calls 5 to 8 of the helper. The kext cannot do that. The device is made without it, so when the helper dies the
 * disk goes away, as it does on 27.2.1.
 *
 * A new helper also registers one wake-up port more than the depth it was given (17 for 16), and gives up when that one
 * is refused. The kext wakes ports 0 to depth - 1 only, so the last one is accepted and let go.
 */
#define X27_DI_KEXT 9u
#define X27_DI_NEW 11u
#define X27_DI_PERSISTENT 4u
#define X27_DI_STASH_FILE 5u            /* what a new helper would need to open the image's files again */

ORIGINAL(x27_di_create_original);
ORIGINAL(x27_di_connect_original);
ORIGINAL(x27_di_method_original);
ORIGINAL(x27_di_port_original);

/* IOExternalMethodArguments, up to what is used here (IOKit/IOUserClient.h) */
struct x27_di_arguments {
	uint32_t version, selector;
	uint64_t wake_port;
	void *async_reference;
	uint32_t async_count, pad0;
	const uint64_t *scalar;
	uint32_t scalar_count, pad1;
	void *structure;                /* the kernel's own copy of what the program sent */
	uint32_t structure_size;
};
_Static_assert(offsetof(struct x27_di_arguments, scalar) == 0x20 && offsetof(struct x27_di_arguments, structure) == 0x30 &&
    offsetof(struct x27_di_arguments, structure_size) == 0x38, "IOExternalMethodArguments");

extern int x27_di_create_original(void *client, void *reference, struct x27_di_arguments *arguments);
extern int x27_di_connect_original(void *client, void *reference, struct x27_di_arguments *arguments);
extern int x27_di_method_original(void *client, uint32_t selector, struct x27_di_arguments *arguments, void *dispatch,
    void *target, void *reference);
int x27_di_create(void *client, void *reference, struct x27_di_arguments *arguments);
int x27_di_connect(void *client, void *reference, struct x27_di_arguments *arguments);
int x27_di_method(void *client, uint32_t selector, struct x27_di_arguments *arguments, void *dispatch, void *target,
    void *reference);

/* The version is the first word of both. Any version but 11 goes on as it is, and the kext judges it. */
static int
x27_di_translate(struct x27_di_arguments *arguments, uint32_t size)
{
	uint32_t *version = arguments->structure;

	if (!version || arguments->structure_size != size || *version != X27_DI_NEW) {
		return 0;
	}
	*version = X27_DI_KEXT;
	return 1;
}

int
x27_di_create(void *client, void *reference, struct x27_di_arguments *arguments)
{
	static volatile UInt32 told;

	if (x27_di_translate(arguments, 0x840)) {
		((uint8_t *)arguments->structure)[7] &= (uint8_t)~X27_DI_PERSISTENT;
		if (!OSBitOrAtomic(1, &told)) {
			printf("Blade Native 27: disk images go from version %u to %u\n", X27_DI_NEW, X27_DI_KEXT);
		}
	}
	return x27_di_create_original(client, reference, arguments);
}

int
x27_di_connect(void *client, void *reference, struct x27_di_arguments *arguments)
{
	x27_di_translate(arguments, 0x440);
	return x27_di_connect_original(client, reference, arguments);
}

/* A refusal here makes the helper eject the disk it is attaching. For 6 to 8 it has a way out, so the kext refuses those. */
int
x27_di_method(void *client, uint32_t selector, struct x27_di_arguments *arguments, void *dispatch, void *target,
    void *reference)
{
	return selector == X27_DI_STASH_FILE ? 0 :
	       x27_di_method_original(client, selector, arguments, dispatch, target, reference);
}

/* DIDeviceIOUserClient: the depth the helper was given, which is the number of ports there is room for */
#define X27_DI_DEPTH(client) (*(const uint16_t *)((const uint8_t *)(client) + 0xd8))

extern void iokit_release_port_send(void *port);
extern int x27_di_port_original(void *client, void *port, uint32_t type, uint32_t reference);
int x27_di_port(void *client, void *port, uint32_t type, uint32_t reference);

/* Whoever answers success owns the send right that came with the call. */
int
x27_di_port(void *client, void *port, uint32_t type, uint32_t reference)
{
	uint32_t depth = X27_DI_DEPTH(client);

	if (!depth || type != depth) {
		return x27_di_port_original(client, port, type, reference);
	}
	if (port) {
		iokit_release_port_send(port);
	}
	return 0;
}
