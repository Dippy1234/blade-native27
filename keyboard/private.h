/*
 * What Apple's published keyboard filter (IOHIDFamily, IOHIDKeyboardFilter.mm) needs and Apple's published headers leave out. The function table was read
 * from the filter's own source and compared with the ARM one in macOS 27.3.1 (the same 15 places, the same ones empty); the numbers come from that program too.
 */
#pragma once
#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFPlugInCOM.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/hid/IOHIDEventTypes.h>
#include <IOKit/hid/hidobjcbase.h>
#include <dispatch/dispatch.h>
#include <mach/mach.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
	void *_reserved;
	HRESULT (*QueryInterface)(void *self, REFIID iid, LPVOID *ppv);
	ULONG (*AddRef)(void *self);
	ULONG (*Release)(void *self);
	SInt32 (*match)(void *self, IOHIDServiceRef service, IOOptionBits options);
	IOHIDEventRef (*filter)(void *self, IOHIDEventRef event);
	void *none1;
	void (*open)(void *self, IOHIDServiceRef service, IOOptionBits options);
	void (*close)(void *self, IOHIDServiceRef service, IOOptionBits options);
	void (*scheduleWithDispatchQueue)(void *self, dispatch_queue_t queue);
	void (*unscheduleFromDispatchQueue)(void *self, dispatch_queue_t queue);
	CFTypeRef (*copyPropertyForClient)(void *self, CFStringRef key, CFTypeRef client);
	void (*setPropertyForClient)(void *self, CFStringRef key, CFTypeRef property, CFTypeRef client);
	void *none2;
	void (*setEventCallback)(void *self, IOHIDServiceEventCallback callback, void *target, void *refcon);
} IOHIDServiceFilterPlugInInterface;
#define BLADE_UUID(...) CFUUIDGetConstantUUIDWithBytes(kCFAllocatorSystemDefault, __VA_ARGS__)
#define kIOHIDServiceFilterPlugInTypeID BLADE_UUID(0x6B, 0x03, 0x40, 0xD3, 0x57, 0x98, 0x40, 0x64, 0xAA, 0x17, 0x92, 0x04, 0xC7, 0xB0, 0x6F, 0xFD)
#define kIOHIDSimpleServiceFilterPlugInInterfaceID BLADE_UUID(0x05, 0x05, 0xD7, 0x8D, 0x4F, 0x4E, 0x4C, 0x41, 0xA3, 0xA6, 0xC7, 0xA7, 0x7B, 0x41, 0xBD, 0xAC)
#define kIOHIDServiceFilterPlugInInterfaceID BLADE_UUID(0xC7, 0x10, 0x95, 0x1D, 0x18, 0x40, 0x45, 0x6E, 0x82, 0xE7, 0xFC, 0xA1, 0xA0, 0xFA, 0x7F, 0xE4)
/* IOKit's own functions, as the filter calls them; all are exported by macOS 27's IOKit. */
extern const CFStringRef kIOHIDServiceCapsLockLEDKey, kIOHIDServiceCapsLockLEDKey_Auto, kIOHIDServiceCapsLockLEDKey_Inhibit;
extern const CFStringRef kIOHIDServiceCapsLockLEDKey_Off, kIOHIDServiceCapsLockLEDKey_On, kIOHIDServiceCapsLockLEDOnKey;
typedef uint32_t IOHIDEventField;
typedef uint32_t IOHIDEventOptionBits;
typedef double IOHIDFloat;
IOHIDEventRef IOHIDEventCreateKeyboardEvent(CFAllocatorRef, uint64_t time, uint32_t page, uint32_t usage, Boolean down, IOOptionBits);
IOHIDEventRef IOHIDEventCreateVendorDefinedEvent(CFAllocatorRef, uint64_t time, uint32_t page, uint32_t usage, uint32_t version, const uint8_t *data, CFIndex size, IOOptionBits);
IOHIDEventRef IOHIDEventCreateCopy(CFAllocatorRef, IOHIDEventRef);
IOHIDEventType IOHIDEventGetType(IOHIDEventRef);
CFArrayRef IOHIDEventGetChildren(IOHIDEventRef);
void IOHIDEventAppendEvent(IOHIDEventRef, IOHIDEventRef child, IOOptionBits);
CFIndex IOHIDEventGetIntegerValue(IOHIDEventRef, IOHIDEventField);
void IOHIDEventSetIntegerValue(IOHIDEventRef, IOHIDEventField, CFIndex);
IOOptionBits IOHIDEventGetEventFlags(IOHIDEventRef);
void IOHIDEventSetEventFlags(IOHIDEventRef, IOOptionBits);
void IOHIDEventSetTimeStamp(IOHIDEventRef, uint64_t);
void _IOHIDEventSetAttachment(IOHIDEventRef, CFStringRef key, CFTypeRef value, IOOptionBits);
CFTypeRef _IOHIDEventCopyAttachment(IOHIDEventRef, CFStringRef key, IOOptionBits);
void _IOHIDEventRemoveAttachment(IOHIDEventRef, CFStringRef key, IOOptionBits);
CFTypeRef IOHIDServiceCopyProperty(IOHIDServiceRef, CFStringRef key);
Boolean IOHIDServiceSetProperty(IOHIDServiceRef, CFStringRef key, CFTypeRef value);
CFTypeRef IOHIDServiceGetRegistryID(IOHIDServiceRef);
Boolean IOHIDServiceConformsTo(IOHIDServiceRef, uint32_t page, uint32_t usage);
IOReturn IOHIDServiceSetElementValue(IOHIDServiceRef, uint32_t page, uint32_t usage, CFIndex value);
CFStringRef IOHIDEventSystemConnectionGetUUID(IOHIDEventSystemConnectionRef);
Boolean IOHIDEventSystemConnectionHasEntitlement(IOHIDEventSystemConnectionRef, CFStringRef);
void IOHIDEventSystemConnectionGetAuditToken(IOHIDEventSystemConnectionRef, audit_token_t *);
#ifdef __cplusplus
}
#endif
#define kIOHIDFamilyPreferenceApplicationID CFSTR("com.apple.iohid")
#define kIOHIDKeyboardRestoreStateKey "HIDRestoreKBDState"
#define kIOHIDServiceCapsLockDelayKey "CapsLockDelay"
#define kIOHIDServiceCapsLockLEDInhibitKey "HIDCapsLockLEDInhibit"
#define kIOHIDServiceFilterDebugKey "ServiceFilterDebug"
#define kIOHIDServiceModifierMappingDstKey "HIDKeyboardModifierMappingDst"
#define kIOHIDServiceModifierMappingPairsKey "HIDKeyboardModifierMappingPairs"
#define kIOHIDServiceModifierMappingSrcKey "HIDKeyboardModifierMappingSrc"
#define kIOHIDServiceSlowKeysDelayKey "HIDSlowKeysDelay"
#define kIOHIDServiceStickyKeysDisabledKey "HIDStickyKeysDisabled"
#define kIOHIDServiceStickyKeysOnKey "HIDStickyKeysOn"
#define kIOHIDServiceStickyKeysShiftTogglesKey "HIDStickyKeysShiftToggles"
#define kHIDPage_AppleVendorKeyboard 0xFF01
#define kHIDPage_AppleVendorTopCase 0x00FF
#define kHIDPage_AppleVendorDisplayCover 0xFF09
#define kHIDUsage_AppleVendorKeyboard_Function 0x0003
#define kHIDUsage_AV_TopCase_KeyboardFn 0x0003
#define kHIDUsage_AV_TopCase_VideoMirror 0x0006
#define kHIDUsage_AV_TopCase_IlluminationToggle 0x0007
#define kHIDUsage_AppleVendorKeyboard_CapsLockState 0x0022
