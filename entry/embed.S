.section .rdata,"dr"
.balign 4096
.globl blade_payload
blade_payload:
.incbin "build/vstart/payload.bin"
