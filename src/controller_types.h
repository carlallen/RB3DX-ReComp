// rb3dx - ReXGlue Recompiled Project
//
// What kind of device the game sees on each controller slot, and whether it sees the slot at all.
//
// The game tells instruments apart by the capabilities XamInputGetCapabilities reports: the
// device subtype, and for drums the flags and the button mask. The SDK takes the capabilities from
// the input driver, and the SDL driver goes by SDL's joystick type, so an instrument can show up as
// a plain controller. src/instrument_detect.cpp corrects the subtype of controllers that can say
// what they are. The player picks a type for each controller when it first presses A
// (src/controller_setup.cpp), and src/xam_users.cpp writes it into the capabilities the game reads.
// Until then the game does not see the controller.
//
// The values follow Santroller (github.com/sanjay900/Santroller), firmware that makes a
// controller act as each of these instruments: include/protocols/xinput.hpp for the subtypes and
// XInputGamepadDevice::input_capabilities in src/emulation/usb/xinput_device.cpp for the rest.
// Taken from the launcher branch.

#pragma once

#include <optional>
#include <span>

#include <rex/types.h>

#include "profiles.h"

namespace rex::hid {
class IInputSystem;
}

namespace rb3dx {

/** XINPUT_DEVSUBTYPE values of the types the player can pick. */
inline constexpr u8 kSubtypeGamepad = 0x01;
inline constexpr u8 kSubtypeGuitar = 0x06;           // Rock Band guitars.
inline constexpr u8 kSubtypeGuitarAlternate = 0x07;  // Guitar Hero guitars.
inline constexpr u8 kSubtypeDrums = 0x08;
inline constexpr u8 kSubtypeKeys = 0x0F;

/** A type the player can pick. Fields left empty keep what the input driver reports. */
struct ControllerType {
  const char* name;
  u8 subtype;
  std::optional<u16> flags = {};
  std::optional<u16> buttons = {};
};

/** The types offered. Index 0 is Automatic, which keeps the detected type. */
std::span<const ControllerType> ControllerTypes();

/** The type with a subtype, as an index into ControllerTypes(), or 0 for none. */
u8 TypeOfSubtype(u8 subtype);

/** The name of a subtype that a driver reports, such as "Rock Band guitar". */
const char* SubtypeName(u8 subtype);

/**
 * Shows a slot to the game with a type, as an index into ControllerTypes(), or hides it again.
 * Any thread.
 */
void SetSlotReady(u32 user, bool ready, u8 type_index = 0);

/** Whether the game sees the controller on a slot. Any thread. */
bool IsSlotReady(u32 user);

/** The type the game sees on a slot, or null for Automatic. Any thread. */
const ControllerType* GetSlotType(u32 user);

/**
 * Gives a controller slot a game pad, the lowest one free, so the controllers become players 1 to
 * 4 in the order they press A. A slot that has one keeps it. Any thread.
 *
 * @return The game pad, or nothing when all four are taken.
 */
std::optional<u32> AssignPad(u32 slot);

/** Frees the game pad of a controller slot, for the next controller that presses A. Any thread. */
void ReleasePad(u32 slot);

/** The controller slot behind a game pad, or nothing. Any thread. */
std::optional<u32> PadSlot(u32 pad);

/** The game pad of a controller slot, or nothing. Any thread. */
std::optional<u32> SlotPad(u32 slot);

/**
 * Whether a controller is on a slot. User 0 always reads, from the SDK's idle pad when no
 * controller is there, so for it this also asks the pad's driver. Any thread.
 */
bool HasController(rex::hid::IInputSystem& input, u32 user);

}  // namespace rb3dx
