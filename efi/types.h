#pragma once
// x64 UEFI. Microsoft ABI via Clang's Windows target.
typedef unsigned long long U;
typedef unsigned int D;
typedef unsigned short W;
typedef unsigned char B;
typedef struct { D a; W b,c; B d[8]; } Guid;
typedef struct { Guid id; void *table; } Config;
typedef struct { void *reset; U (*print)(void *,const W *); } Console;
typedef struct { U header[3]; void *slot[44]; } Services;
typedef struct {
 U header[3]; W *vendor; D rev,pad; void *inHandle,*in,*outHandle;
 Console *out; void *errHandle,*err,*runtime; Services *boot; U count; Config *config;
} System;
typedef struct { D version,width,height,format,mask[4],stride; } Info;
typedef struct { D max,index; Info *info; U size,base,bytes; } Mode;
typedef struct { void *query,*set,*blt; Mode *mode; } Gop;
_Static_assert(__builtin_offsetof(System,boot)==96,"EFI_SYSTEM_TABLE");
