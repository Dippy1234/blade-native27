// This build uses the ACPI-only table supplied by the bound loader.
{
    boot_args *args = (boot_args *)PE_state.bootArgs;
    if (args->Version != kBootArgsVersion2 || args->efiMode != kBootArgsEfiMode64 ||
        !args->efiSystemTable || args->efiSystemTable > (1U << 30) - sizeof(EFI_SYSTEM_TABLE_64)) {
        panic("Blade Native 27: invalid ACPI handoff address");
    }
    EFI_SYSTEM_TABLE_64 *table = (EFI_SYSTEM_TABLE_64 *)ml_static_ptovirt(args->efiSystemTable);
    if (table->Hdr.HeaderSize != sizeof(*table) || table->RuntimeServices ||
        table->NumberOfTableEntries != 1 ||
        table->ConfigurationTable != args->efiSystemTable + sizeof(*table)) {
        panic("Blade Native 27: expected ACPI-only EFI table");
    }
    efi_set_tables_64(table);
    if (gPEEFISystemTable != table || gPEEFIRuntimeServices) {
        panic("Blade Native 27: rejected ACPI handoff table");
    }
}
