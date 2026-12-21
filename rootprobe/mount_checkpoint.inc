// Inserted after the confirmed APFS mount and root vnode setup.
#ifndef BLADE_LAUNCHD
__attribute__((noreturn))
#endif
static void blade_check_mounted_system(mount_t mounted)
{
    static char bytes[sizeof(blade_expected_version) + 1];
    vnode_t version_file = NULLVP;
    vfs_context_t context = vfs_context_kernel();
    int unread = sizeof(bytes);
    int error;

    if (!mounted || !(vfs_flags(mounted) & MNT_RDONLY) ||
        strcmp(vfs_statfs(mounted)->f_fstypename, blade_root_type) != 0) {
        panic("Blade Native 27: root is not read-only %s (%s)", blade_root_type,
            mounted ? vfs_statfs(mounted)->f_fstypename : "none");
    }

    error = vnode_lookup("/System/Library/CoreServices/SystemVersion.plist",
        VNODE_LOOKUP_NOFOLLOW_ANY | VNODE_LOOKUP_NOCROSSMOUNT, &version_file, context);
    if (error || !version_file) {
        panic("Blade Native 27: SystemVersion lookup failed (%d)", error);
    }
    if (vnode_vtype(version_file) != VREG || vnode_mount(version_file) != mounted) {
        vnode_put(version_file);
        panic("Blade Native 27: SystemVersion is outside the verified root");
    }
    error = vn_rdwr(UIO_READ, version_file, bytes, sizeof(bytes), 0, UIO_SYSSPACE,
        0, vfs_context_ucred(context), &unread, vfs_context_proc(context));
    vnode_put(version_file);

    if (error || unread != 1 || memcmp(bytes, blade_expected_version, sizeof(blade_expected_version))) {
        panic("Blade Native 27: SystemVersion readback mismatch (%d)", error);
    }
#ifdef BLADE_LAUNCHD
    // VM-only kernels: go on to the first process.
    printf("Blade Native 27: verified read-only %s root, continuing to launchd\n", blade_root_type);
#else
    panic("Blade Native 27: verified read-only APFS root, macOS 26B131");
#endif
}
