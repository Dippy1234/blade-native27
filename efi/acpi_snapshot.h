// The kernel sees one ACPI configuration entry in loader-owned memory.
// Preserve the real RSDP address and ACPI memory-map types.
#define ACPI_SNAPSHOT_OFFSET 3072
typedef struct {
    System header;
    Config acpi;
} AcpiSnapshot;
_Static_assert(__builtin_offsetof(AcpiSnapshot,acpi)==120,"EFI configuration offset");
_Static_assert(ACPI_SNAPSHOT_OFFSET+sizeof(AcpiSnapshot)<=4096,"snapshot fits tree page");

static int make_acpi_snapshot(AcpiSnapshot *snapshot,U physical,const AcpiMap *map,U rsdp){
    if(!snapshot || physical<4096 || (physical&7) ||
       physical>(1ULL<<30)-sizeof(*snapshot) || !blade_processors(map,rsdp))return 0;
    // 2.10 header. Every service and console pointer is zero.
    for(D i=0;i<sizeof(*snapshot);i++)((volatile B*)snapshot)[i]=0;
    snapshot->header.header[0]=0x5453595320494249ULL;
    snapshot->header.header[1]=((U)sizeof(System)<<32)|0x00020064U;
    snapshot->header.config=(Config*)(physical+__builtin_offsetof(AcpiSnapshot,acpi));
    snapshot->header.count=1;
    snapshot->acpi.id=(Guid){0x8868e871,0xe4f1,0x11d3,{0xbc,0x22,0,0x80,0xc7,0x3c,0x88,0x81}};
    snapshot->acpi.table=(void*)rsdp;
    snapshot->header.header[2]=system_crc_value(&snapshot->header);
    return 1;
}
