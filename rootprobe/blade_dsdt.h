// The Blade's firmware lists its trackpad (\_SB.PC00.I2C0.TPD0) only when I2C0's I2CN is 1. A loose Store in the DSDT,
// outside any method, sets it; Linux runs that, AppleACPIPlatform's old ACPICA does not ("Unsupported module-level
// executable opcode"). So give the Name its value instead: one byte, in the RAM copy that the firmware makes at each
// start. The owner's OpenCore did the same with SSDT-ELAN-I2C0. Plain C++, so that tests run it on the real table.
#pragma once
#include <stdint.h>
#include <stddef.h>

struct BladeMemory {
	uint8_t (*read)(uint64_t);
	void (*write)(uint64_t, uint8_t);
};

static inline uint64_t
blade_acpi_number(const BladeMemory &m, uint64_t at, unsigned bytes)
{
	uint64_t value = 0;
	for (unsigned i = 0; i < bytes; i++) {
		value |= (uint64_t) m.read(at + i) << (8 * i);
	}
	return value;
}

// The table's length, or 0 unless its name, length and checksum are right.
static inline uint32_t
blade_acpi_table(const BladeMemory &m, uint64_t at, const char *name)
{
	if (!at) {
		return 0;
	}
	for (unsigned i = 0; i < 4; i++) {
		if (m.read(at + i) != (uint8_t) name[i]) {
			return 0;
		}
	}
	uint32_t length = (uint32_t) blade_acpi_number(m, at + 4, 4);
	uint8_t sum = 0;
	if (length < 36 || length > 1048576) {
		return 0;
	}
	for (uint32_t i = 0; i < length; i++) {
		sum += m.read(at + i);
	}
	return sum ? 0 : length;
}

// Null when the trackpad is now listed, else why nothing was changed.
static inline const char *
blade_list_trackpad(const BladeMemory &m, uint64_t rsdp)
{
	// Scope (_SB.PC00.I2C0) { Name (I2CN, 0) Name (I2CX, 0) I2CN = SDS0
	static const uint8_t code[] = {'/', 3, '_', 'S', 'B', '_', 'P', 'C', '0', '0', 'I', '2', 'C', '0',
		                       8, 'I', '2', 'C', 'N', 0, 8, 'I', '2', 'C', 'X', 0, 0x70, 'S', 'D', 'S', '0',
		                       'I', '2', 'C', 'N'};
	const unsigned value = 19;      // where the 0 of I2CN is
	static const char signature[] = "RSD PTR ";
	for (unsigned i = 0; i < 8; i++) {
		if (!rsdp || m.read(rsdp + i) != (uint8_t) signature[i]) {
			return "no ACPI root";
		}
	}
	uint64_t xsdt = blade_acpi_number(m, rsdp + 24, 8), dsdt = 0, found = 0;
	uint32_t length = m.read(rsdp + 15) < 2 ? 0 : blade_acpi_table(m, xsdt, "XSDT");
	for (uint32_t at = 36; at + 8 <= length; at += 8) {
		uint64_t facp = blade_acpi_number(m, xsdt + at, 8);
		uint32_t size = blade_acpi_table(m, facp, "FACP");
		if (size >= 148) {
			dsdt = blade_acpi_number(m, facp + 140, 8);
		}
		if (size >= 44 && !dsdt) {
			dsdt = blade_acpi_number(m, facp + 40, 4);
		}
	}
	length = blade_acpi_table(m, dsdt, "DSDT");
	if (!length) {
		return "no DSDT";
	}
	for (uint32_t at = 36; at + sizeof(code) <= length; at++) {
		unsigned i = 0;
		while (i < sizeof(code) && m.read(dsdt + at + i) == code[i]) {
			i++;
		}
		if (i == sizeof(code)) {
			if (found) {
				return "two trackpad settings";
			}
			found = dsdt + at + value;
		}
	}
	if (!found) {
		return "no trackpad setting";
	}
	m.write(found, 1);
	m.write(dsdt + 9, (uint8_t) (m.read(dsdt + 9) - 1));    // the checksum
	return blade_acpi_table(m, dsdt, "DSDT") == length && m.read(found) == 1 ? nullptr : "the table cannot be written";
}
