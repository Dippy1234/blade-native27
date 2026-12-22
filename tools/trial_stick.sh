#!/bin/bash
# Replaced on 2026-12-22: the 27.3.1 trial is now a choice in the stick's start-up menu, next to the safe 27.2.1.
case "${1:-}" in --back) set -- --undo;; esac
exec bash "$(dirname "$0")/usb_menu.sh" "$@"
