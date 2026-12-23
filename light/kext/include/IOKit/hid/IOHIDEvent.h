// IOHIDFamily's event, as far as BladeLight uses it: Apple's SDK names this header but leaves it out.
#pragma once
#include <libkern/c++/OSObject.h>
#include <IOKit/IOTypes.h>
class IOHIDEvent : public OSObject {
public:
	static IOHIDEvent *ambientLightSensorEvent(UInt64 time, UInt32 level, UInt32 channel0, UInt32 channel1, UInt32 channel2, UInt32 channel3,
	    IOOptionBits options);
};
