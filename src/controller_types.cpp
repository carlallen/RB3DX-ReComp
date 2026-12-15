// rb3dx - ReXGlue Recompiled Project

#include "controller_types.h"

#include <array>
#include <atomic>
#include <iterator>
#include <mutex>

#include <rex/hid/input_system.h>
#include <rex/hid/pad.h>
#include <rex/logging/log_category.h>

namespace rb3dx {
namespace {

constexpr u8 kGuitar = 0x06;           // Rock Band guitars.
constexpr u8 kGuitarAlternate = 0x07;  // Guitar Hero guitars.
constexpr u8 kProKeys = 0x0F;

// Capability flag. Rock Band 2 drum kits set it, Guitar Hero kits do not.
constexpr u16 kFlagForceFeedback = 0x0001;

const ControllerType kTypes[] = {
    {.name = "Automatic", .subtype = 0},
    {.name = "Gamepad", .subtype = kSubtypeGamepad},
    {.name = "Rock Band guitar", .subtype = kGuitar, .flags = kFlagForceFeedback},
    {.name = "Guitar Hero guitar", .subtype = kGuitarAlternate, .flags = kFlagForceFeedback},
    // Rock Band drums. The flag marks a Rock Band 2 kit, and the button mask has the second kick
    // pedal, as the MIDI Pro Adapter reports it.
    {.name = "Drums", .subtype = kSubtypeDrums, .flags = kFlagForceFeedback, .buttons = 0xF7FF},
    {.name = "Keys", .subtype = kProKeys, .flags = kFlagForceFeedback},
};

std::array<std::atomic<u8>, kMaxUsers> g_slot_types{};
std::array<std::atomic<bool>, kMaxUsers> g_slot_ready{};

std::mutex g_pad_mutex;
std::array<std::optional<u32>, kMaxUsers> g_pad_slot;  // Game pad -> controller slot.

std::optional<u32> FindPadLocked(u32 slot) {
  for (u32 pad = 0; pad < kMaxUsers; ++pad) {
    if (g_pad_slot[pad] == slot) {
      return pad;
    }
  }
  return std::nullopt;
}

}  // namespace

std::optional<u32> AssignPad(u32 slot) {
  if (slot >= kMaxUsers) {
    return std::nullopt;
  }
  std::lock_guard lock(g_pad_mutex);
  if (const auto pad = FindPadLocked(slot)) {
    return pad;
  }
  for (u32 pad = 0; pad < kMaxUsers; ++pad) {
    if (!g_pad_slot[pad]) {
      g_pad_slot[pad] = slot;
      REXLOG_INFO("controllers: controller slot {} is player {}", slot + 1, pad + 1);
      return pad;
    }
  }
  return std::nullopt;
}

void ReleasePad(u32 slot) {
  std::lock_guard lock(g_pad_mutex);
  if (const auto pad = FindPadLocked(slot)) {
    g_pad_slot[*pad].reset();
    REXLOG_INFO("controllers: player {} is free again", *pad + 1);
  }
}

std::optional<u32> PadSlot(u32 pad) {
  if (pad >= kMaxUsers) {
    return std::nullopt;
  }
  std::lock_guard lock(g_pad_mutex);
  return g_pad_slot[pad];
}

std::optional<u32> SlotPad(u32 slot) {
  std::lock_guard lock(g_pad_mutex);
  return FindPadLocked(slot);
}

std::span<const ControllerType> ControllerTypes() { return kTypes; }

const char* SubtypeName(u8 subtype) {
  switch (subtype) {
    case kSubtypeGamepad: return "Gamepad";
    case 0x02: return "Wheel";
    case 0x03: return "Arcade stick";
    case 0x04: return "Flight stick";
    case 0x05: return "Dance pad";
    case kGuitar: return "Rock Band guitar";
    case kGuitarAlternate: return "Guitar Hero guitar";
    case kSubtypeDrums: return "Drums";
    case 0x09: return "Stage kit";
    case 0x0B: return "Bass guitar";
    case kProKeys: return "Keys";
    case 0x13: return "Arcade pad";
    case 0x17: return "Turntable";
    case 0x19: return "Pro guitar";
    default: return "Gamepad";
  }
}

void SetSlotReady(u32 user, bool ready, u8 type_index) {
  if (user >= kMaxUsers) {
    return;
  }
  const u8 index = type_index < std::size(kTypes) ? type_index : 0;
  // The type first, so a game thread that sees the slot ready also sees its type.
  g_slot_types[user].store(ready ? index : 0);
  if (g_slot_ready[user].exchange(ready) == ready) {
    return;
  }
  if (ready) {
    REXLOG_INFO("controllers: slot {} is {} (subtype {:#04x}), the game sees it", user + 1,
                kTypes[index].name, kTypes[index].subtype);
  } else {
    REXLOG_INFO("controllers: slot {} is hidden from the game", user + 1);
  }
}

bool IsSlotReady(u32 user) { return user < kMaxUsers && g_slot_ready[user].load(); }

const ControllerType* GetSlotType(u32 user) {
  if (user >= kMaxUsers) {
    return nullptr;
  }
  const u8 index = g_slot_types[user].load();
  return index ? &kTypes[index] : nullptr;
}

bool HasController(rex::hid::IInputSystem& input, u32 user) {
  if (user >= kMaxUsers || !input.GetState(user)) {
    return false;
  }
  if (user != 0) {
    return true;
  }
  // Keyboard and mouse act as the pad of user 0 in mnk mode.
  if (input.GetSettings().mnk_mode.Get()) {
    return true;
  }
  const auto info = input.GetPadInfo(0);
  return info && (info->type != rex::hid::PadType::kUnknown || info->vendor != 0);
}

}  // namespace rb3dx
