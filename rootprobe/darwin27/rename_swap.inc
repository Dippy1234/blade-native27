/*
 * The 25G342 Sandbox kext takes two locks in mpo_vnode_notify_will_rename_swap and releases them in the hook it puts in
 * mpo_reserved16 (hook_vnode_notify_end_rename_swap). The published kernel never calls that one. Called after every
 * attempted swap, with the same checks as the first hook, so the same policies see both.
 */
typedef void blade_end_rename_swap_t(kauth_cred_t, struct vnode *, struct label *, struct vnode *, struct label *);

void mac_vnode_notify_end_rename_swap(vfs_context_t ctx, struct vnode *fvp, struct vnode *tvp);
void
mac_vnode_notify_end_rename_swap(vfs_context_t ctx, struct vnode *fvp, struct vnode *tvp)
{
	kauth_cred_t cred;

#if SECURITY_MAC_CHECK_ENFORCE
	if (!mac_vnode_enforce) {
		return;
	}
#endif
	cred = vfs_context_ucred(ctx);
	if (!mac_cred_check_enforce(cred)) {
		return;
	}
	MAC_POLICY_ITERATE({
		blade_end_rename_swap_t *end = __unsafe_forge_single(blade_end_rename_swap_t *,
		    (void *)mpc->mpc_ops->mpo_reserved16);
		if (end != NULL) {
			end(cred, fvp, mac_vnode_label(fvp), tvp, mac_vnode_label(tvp));
		}
	});
}

