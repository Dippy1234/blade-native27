// Only for the three audited types in two Intel probe units.
// Unsupported tokens must fail compilation. See osfmk/kern/kalloc.h:780.
#if !__has_builtin(__builtin_xnu_type_summary) && !__has_builtin(__builtin_xnu_type_signature)
#define __builtin_xnu_type_summary(T) blade_summary_##T
#define __builtin_xnu_type_signature(T) blade_signature_##T
#define blade_summary_x86_affinity_set_t ((1u<<1)|(1u<<2))
#define blade_signature_x86_affinity_set_t "1112"
#define blade_summary_lck_spin_t (1u<<2)
#define blade_signature_lck_spin_t "2"
#define blade_summary_lck_mtx_t (1u<<2)
#define blade_signature_lck_mtx_t "22"
#endif
