// rb3dx - ReXGlue Recompiled Project
//
// Corrects the device subtype in a controller's capabilities.
//
// The SDK takes the subtype from SDL, and SDL calls every instrument without XInput a gamepad.
// Santroller (github.com/sanjay900/Santroller) firmware answers when asked: output report 0x10
// makes it send input report 0x10, whose first byte is its SubType (proto/enums.proto). On Linux
// the type is read from the USB descriptors when they have it, which needs no extra permissions.

#pragma once

#include <optional>

#include <rex/types.h>

namespace rb3dx {

/**
 * Asks the controller on a slot what it is. Waits up to 100 ms for the answer, so call it once for
 * each controller, without a lock held.
 *
 * @return Its XINPUT_DEVSUBTYPE, 0 when it does not say, or nothing when SDL has no controller on
 *         the slot (yet).
 */
std::optional<u8> AskSubtype(u32 slot);

}  // namespace rb3dx
