/*
 * macOS 27's posix_spawnattr, recognised by its size. psa_sec_flags has 32 bits and one byte follows it, so the fields
 * after psa_launch_type lie 8 bytes further on. Read with macOS 26's layout, the 10 s throttle timeout became the hard
 * limit of kqworkloops and daemons were killed. From the owner's hosted kernel.
 */
#define BLADE_SPAWNATTR_27_SIZE 0x100
#define BLADE_SPAWNATTR_27_TAIL 0xac

static int
blade_spawnattr_27(user_addr_t attrp, struct _posix_spawnattr *psa)
{
	struct {
		uint32_t sec_flags;
		uint32_t unknown;
		uint32_t crash_count;
		uint32_t throttle_timeout;
		uint32_t kqworkloop_soft_limit;
		uint32_t kqworkloop_hard_limit;
		uint32_t conclave_mem_limit;
	} tail;
	int error = copyin(attrp + BLADE_SPAWNATTR_27_TAIL, &tail, sizeof(tail));

	if (error) {
		return error;
	}
	psa->psa_sec_flags = (uint16_t)tail.sec_flags;
	psa->psa_crash_count = tail.crash_count;
	psa->psa_throttle_timeout = tail.throttle_timeout;
	psa->psa_kqworkloop_soft_limit = tail.kqworkloop_soft_limit;
	psa->psa_kqworkloop_hard_limit = tail.kqworkloop_hard_limit;
	psa->psa_conclave_mem_limit = tail.conclave_mem_limit;
	return 0;
}

