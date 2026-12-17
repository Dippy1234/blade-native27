ENTRY(_start)
PHDRS {
  payload PT_LOAD FLAGS(7);
  transition PT_LOAD FLAGS(5);
  shim PT_LOAD FLAGS(7);
}
SECTIONS {
  . = 0x100000;
  .payload : { *(.payload) } :payload
  .scratch : { *(.scratch) } :payload
  . = 0x3000000;
  .transition : { *(.transition) } :transition
  . = 0x4000000;
  .text : { *(.text) *(.rodata) } :shim
  .bss : { *(.bss) } :shim
}
