// Port lists for the two Blade USB controllers. Without one, AppleUSBXHCIPCI builds
// its ports from the firmware's ACPI tables; on the Blade none ever powered up.
// Numbers are the firmware's own _ADR values. Connector 3 is a plain USB 3 socket,
// so a USB-C socket does not wait for Apple's USB-C manager; 255 is internal.
#include <IOKit/IOCatalogue.h>
#include <libkern/c++/OSUnserialize.h>

struct BladePort { uint8_t number, connector; };

static void
blade_add_ports(const char *pci_match, const BladePort *ports, unsigned count)
{
	OSString *error = nullptr;
	char xml[768];
	snprintf(xml, sizeof(xml),
	    "<dict><key>CFBundleIdentifier</key><string>com.apple.driver.usb.AppleUSBXHCIPCI</string>"
	    "<key>IOClass</key><string>AppleUSBXHCIPCI</string><key>IOProviderClass</key><string>IOPCIDevice</string>"
	    "<key>IOPCIPauseCompatible</key><true/><key>IOPCITunnelCompatible</key><true/><key>IOPCIUseDeviceMapper</key><true/>"
	    "<key>IOPCIPrimaryMatch</key><string>%s</string>"
	    "<key>IOProbeScore</key><integer size=\"32\">5000</integer></dict>", pci_match);
	OSObject *parsed = OSUnserializeXML(xml, &error);
	OSDictionary *personality = OSDynamicCast(OSDictionary, parsed);
	OSDictionary *list = OSDictionary::withCapacity(count);
	OSArray *drivers = OSArray::withCapacity(1);
	uint32_t highest = 0;
	if (!personality || !list || !drivers) {
		panic("Blade Native 27: USB port list");
	}
	for (unsigned i = 0; i < count; i++) {
		uint32_t number = ports[i].number;
		char name[8];
		OSDictionary *port = OSDictionary::withCapacity(2);
		OSData *data = OSData::withBytes(&number, sizeof(number));
		OSNumber *connector = OSNumber::withNumber(ports[i].connector, 8);
		snprintf(name, sizeof(name), "BP%02u", number);
		port->setObject("usb-port-number", data);
		port->setObject("UsbConnector", connector);
		list->setObject(name, port);
		highest = number > highest ? number : highest;
		connector->release();
		data->release();
		port->release();
	}
	OSData *total = OSData::withBytes(&highest, sizeof(highest));
	personality->setObject("port-count", total);
	personality->setObject("ports", list);
	drivers->setObject(personality);
	if (!gIOCatalogue->addDrivers(drivers, false)) {
		panic("Blade Native 27: USB port list refused");
	}
	total->release();
	drivers->release();
	list->release();
	parsed->release();
}

static void
blade_usb_ports(void)
{
	static const BladePort usbc[] = {{1, 3}, {2, 3}, {4, 3}};                  // HS01 SS01 SS03 (the Micron)
	static const BladePort pch[] = {{1, 3}, {2, 3}, {3, 3}, {4, 3}, {5, 255}, {7, 255}, // HS01-05, HS07 (keyboard)
		                        {10, 3},                                   // HS10: a socket; the owner's mouse
		                        {17, 3}, {19, 3}, {20, 3}};                // SS01 SS03 SS04
#ifdef BLADE_SURFACE
	// Surface Laptop Studio: two USB-C sockets. Their USB 3 lines are on the Thunderbolt xHCI (8086:9A13, HS01 then SS01-SS04:
	// ports 1-5, as on the Blade's 9A17); USB 2 devices, the camera and the rest on the PCH xHCI (8086:A0ED, Tiger Lake LP:
	// HS01-HS10 are 1-10, SS01-SS04 13-16). All shown as plain sockets; the keyboard and touchpad are not on USB here.
	static const BladePort surface_usbc[] = {{1, 3}, {2, 3}, {3, 3}, {4, 3}, {5, 3}};
	static const BladePort surface_pch[] = {{1, 3}, {2, 3}, {3, 3}, {4, 3}, {5, 3}, {6, 3}, {7, 3}, {8, 3}, {9, 3}, {10, 3},
		                                {13, 3}, {14, 3}, {15, 3}, {16, 3}};
	blade_add_ports("0x9a138086", surface_usbc, sizeof(surface_usbc) / sizeof(surface_usbc[0]));
	blade_add_ports("0xa0ed8086", surface_pch, sizeof(surface_pch) / sizeof(surface_pch[0]));
	(void)usbc;
	(void)pch;
#else
	blade_add_ports("0x9a178086", usbc, sizeof(usbc) / sizeof(usbc[0]));
	blade_add_ports("0x43ed8086", pch, sizeof(pch) / sizeof(pch[0]));
#endif
#ifdef BLADE_VM_DISK
	static const BladePort vm[] = {{1, 3}, {2, 3}, {3, 3}, {5, 3}, {6, 3}, {7, 3}, {8, 3}};
	blade_add_ports("0x000d1b36", vm, sizeof(vm) / sizeof(vm[0]));
#endif
}
