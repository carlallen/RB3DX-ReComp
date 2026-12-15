// rb3dx - ReXGlue Recompiled Project
//
// Lets the player choose what kind of device the game sees on each controller slot.
//
// The game tells instruments apart by the capabilities XamInputGetCapabilities reports: the
// device subtype, and for drums the flags and the button mask. The SDK takes the capabilities from the input driver, and
// the SDL driver guesses the subtype from the controller's name, so an instrument can show up as
// a plain controller. The launcher sets a type per slot, and src/xam_users.cpp writes it into the
// capabilities the game reads.
//
// The values follow Santroller (github.com/sanjay900/Santroller), firmware that makes a
// controller act as each of these instruments: include/protocols/xinput.hpp for the subtypes and
// XInputGamepadDevice::input_capabilities in src/emulation/usb/xinput_device.cpp for the rest.

#pragma once

#include <array>
#include <filesystem>
#include <optional>
#include <span>

#include <rex/types.h>

#include "profiles.h"

namespace rex::hid {
class IInputSystem;
}

namespace rb3dx {

/** A type the player can pick. Fields left empty keep what the input driver reports. */
struct ControllerType {
  const char* name;  // Shown in the launcher and saved in the file.
  u8 subtype;
  std::optional<u16> flags = {};
  std::optional<u16> buttons = {};
};

/** The types the launcher offers. Index 0 is Automatic, which changes nothing. */
std::span<const ControllerType> ControllerTypes();

/** The name of a subtype that a driver reports, such as "Rock Band guitar". */
const char* SubtypeName(u8 subtype);

/** The chosen type of each slot, as an index into ControllerTypes(). 0 is Automatic. */
using SlotTypes = std::array<u8, kMaxUsers>;

/** Reads <user root>/controller_types.txt, one line per slot: "1 = Rock Band guitar". */
SlotTypes LoadSlotTypes(const std::filesystem::path& file);

/** Writes the file. Logs and returns false when it cannot. */
bool SaveSlotTypes(const std::filesystem::path& file, const SlotTypes& types);

/** Sets the types the game sees. Any thread. */
void SetSlotTypes(const SlotTypes& types);

/** The type the game sees on a slot, or null for Automatic. Any thread. */
const ControllerType* GetSlotType(u32 user);

/**
 * Whether a controller is on a slot. User 0 always reads, from the SDK's idle pad when no
 * controller is there, so for it this also asks the pad's driver. Any thread.
 */
bool HasController(rex::hid::IInputSystem& input, u32 user);

/** Sets the type the game sees on one slot, as an index into ControllerTypes(). Any thread. */
void SetSlotType(u32 slot, u8 index);

/**
 * Marks a slot whose controller the game may see, or clears it. A controller stays hidden from the
 * game until its setup is done. Any thread.
 */
void SetSlotActive(u32 user, bool active);

/** Whether a slot is marked, whether or not its controller is still there. Any thread. */
bool IsSlotActive(u32 user);

/**
 * Whether the game sees the controller on a slot: one is there and the slot is marked. A
 * controller that is gone clears the mark. Any thread.
 */
bool SeenByGame(rex::hid::IInputSystem& input, u32 user);

/**
 * Sets which controller slot each game pad reads: pad 0 reads slots[0], pad 1 slots[1], and so on.
 * Used by the launcher. Any thread.
 */
void SetPadOrder(std::span<const u32> slots);

/** Gives a controller slot the lowest free game pad, or its pad if it has one. Any thread. */
std::optional<u32> AssignPad(u32 slot);

/** Frees the game pad of a controller slot. @return The pad, if it had one. Any thread. */
std::optional<u32> ReleasePad(u32 slot);

/**
 * The controller slot behind a game pad, or nothing when the game sees no controller on that pad.
 * Any thread.
 */
std::optional<u32> GamePadSlot(rex::hid::IInputSystem& input, u32 pad);

}  // namespace rb3dx
