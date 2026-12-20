/* SPDX-License-Identifier: MIT */
/* Included first in Mesa's Intel files on macOS: open, close and mmap of the graphics node go to bladedrm.c. */
#ifndef BLADEDRM_COMPAT_H
#define BLADEDRM_COMPAT_H
#include <fcntl.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#ifdef __cplusplus
extern "C" {
#endif
int bladedrm_open(const char *path, int flags, ...);
int bladedrm_close(int fd);
void *bladedrm_mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off);
int bladedrm_munmap(void *addr, size_t len);
int bladedrm_stat(const char *path, struct stat *st);
int drmIoctl(int fd, unsigned long request, void *arg);
#ifdef __cplusplus
}
#endif
#ifndef BLADEDRM_IMPLEMENTATION
#define open bladedrm_open
#define close bladedrm_close
#define mmap bladedrm_mmap
#define munmap bladedrm_munmap
#define ioctl(fd, request, arg) drmIoctl(fd, request, arg)
#define stat(p, s) bladedrm_stat(p, s)
#endif
#endif
