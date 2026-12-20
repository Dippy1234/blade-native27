/*
 * VM diagnosis lines go to QEMU's debug port (guest.log), whole and at full speed. The emulated serial line is as slow
 * as a real one, the console drops lines when it is behind, and waiting for either slows the boot being watched.
 */
#ifndef BLADE_SAY_H
#define BLADE_SAY_H
extern void blade_say(const char *format, ...) __printflike(1, 2);
#endif
