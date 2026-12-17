#pragma once
// EFI_PCI_IO_PROTOCOL prefix.
typedef struct BladePci {
    void *poll_mem,*poll_io,*mem[2],*io[2];
    U (*read)(struct BladePci*,D,D,U,void*);
    void *write,*copy,*map,*unmap,*alloc,*free,*flush;
    U (*location)(struct BladePci*,U*,U*,U*,U*);
    U (*attributes)(struct BladePci*,D,U,U*);
} BladePci;
_Static_assert(__builtin_offsetof(BladePci,read)==48,"Pci.Read");
_Static_assert(__builtin_offsetof(BladePci,location)==112,"GetLocation");
_Static_assert(__builtin_offsetof(BladePci,attributes)==120,"Attributes");
