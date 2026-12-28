Two build scripts of [xnulinux](https://github.com/AFK-surf/xnulinux) by Heyang Zhou and contributors (GPL-2.0-only, text in `LICENSE`), unchanged. They are kept here because this project needs them
and we did not find them in that project's present version. Our tools look for them in the home folder:

    mkdir -p ~/w/xnulinux-publish/x86/kcgen ~/xnulinux/x86/kexts
    cp outside/xnulinux/kcgen.py ~/w/xnulinux-publish/x86/kcgen/
    cp outside/xnulinux/build.py ~/xnulinux/x86/kexts/
