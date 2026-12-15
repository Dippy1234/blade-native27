umask 077
root="$HOME/blade-native27"
mkdir -p "$root"/{src,build,private,docs,tools,tests,efi} || exit 1
cd "$root" || exit 1
(
  uname -smr
  for field in product_name product_version bios_version; do
    cat "/sys/class/dmi/id/$field"
  done
  lscpu
  free -h
  df -h .
  findmnt -T .
  findmnt -rn -o TARGET,SOURCE,FSTYPE
  lsblk -b -o NAME,PATH,PKNAME,TYPE,SIZE,TRAN,MODEL,SERIAL,WWN,FSTYPE,MOUNTPOINTS
  ls -l /dev/disk/by-id/
  swapon --show
  lspci -nnk
  lsusb -t
  test -d /sys/firmware/efi && echo "UEFI host"
  command -v mokutil && mokutil --sb-state
  systemctl --user is-active blade27.service
  pgrep -l -f '[q]emu-system|[x]nudrmd|[v]m-boot27'
  for tool in git make clang ld.lld lld-link llvm-readobj llvm-objdump python3; do
    command -v "$tool" || echo "Unavailable: $tool"
  done
  for item in xnu86.ko fki.ko BootKC.kc; do
    p="$HOME/macos27/laptop/$item"
    if test -f "$p"; then file "$p"; sha256sum "$p"; fi
  done
) > "private/host-$(date -u +%Y%m%dT%H%M%SZ).txt" 2>&1
