// rb3dx - ReXGlue Recompiled Project

#include "controller_types.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <fstream>
#include <mutex>
#include <string>
#include <string_view>
#include <system_error>

#include <rex/hid/input_system.h>
#include <rex/hid/pad.h>
#include <rex/logging/log_category.h>
#include <rex/string/text.h>

namespace rb3dx {
namespace {

// XINPUT_DEVSUBTYPE values.
constexpr u8 kGamepad = 0x01;
constexpr u8 kGuitar = 0x06;           // Rock Band guitars.
constexpr u8 kGuitarAlternate = 0x07;  // Guitar Hero guitars.
constexpr u8 kDrums = 0x08;
constexpr u8 kProKeys = 0x0F;

// Capability flag. Rock Band 2 drum kits set it, Guitar Hero kits do not.
constexpr u16 kFlagForceFeedback = 0x0001;

const ControllerType kTypes[] = {
    {.name = "Automatic", .subtype = 0},
    {.name = "Gamepad", .subtype = kGamepad},
    {.name = "Rock Band guitar", .subtype = kGuitar, .flags = kFlagForceFeedback},
    {.name = "Guitar Hero guitar", .subtype = kGuitarAlternate, .flags = kFlagForceFeedback},
    // Rock Band drums. The flag marks a Rock Band 2 kit, and the button mask has the second kick
    // pedal, as the MIDI Pro Adapter reports it.
    {.name = "Drums", .subtype = kDrums, .flags = kFlagForceFeedback, .buttons = 0xF7FF},
    {.name = "Keys", .subtype = kProKeys, .flags = kFlagForceFeedback},
};

std::array<std::atomic<u8>, kMaxUsers> g_slot_types{};
std::array<std::atomic<bool>, kMaxUsers> g_slot_active{};

std::mutex g_pad_mutex;
std::array<std::optional<u32>, kMaxUsers> g_pad_slot;  // Game pad -> controller slot.

std::string Lower(std::string_view text) {
  std::string out(text);
  std::transform(out.begin(), out.end(), out.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return out;
}

std::string Trim(std::string_view text) {
  while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) {
    text.remove_prefix(1);
  }
  while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
    text.remove_suffix(1);
  }
  return std::string(text);
}

}  // namespace

std::span<const ControllerType> ControllerTypes() { return kTypes; }

const char* SubtypeName(u8 subtype) {
  switch (subtype) {
    case kGamepad: return "Gamepad";
    case 0x02: return "Wheel";
    case 0x03: return "Arcade stick";
    case 0x04: return "Flight stick";
    case 0x05: return "Dance pad";
    case kGuitar: return "Rock Band guitar";
    case kGuitarAlternate: return "Guitar Hero guitar";
    case kDrums: return "Drums";
    case 0x09: return "Stage kit";
    case 0x0B: return "Bass guitar";
    case kProKeys: return "Keys";
    case 0x13: return "Arcade pad";
    case 0x17: return "Turntable";
    case 0x19: return "Pro guitar";
    default: return "Gamepad";
  }
}

SlotTypes LoadSlotTypes(const std::filesystem::path& file) {
  SlotTypes types{};
  std::ifstream in(file);
  std::string line;
  while (in && std::getline(in, line)) {
    if (line.empty() || line.front() == '#') {
      continue;
    }
    const size_t equals = line.find('=');
    if (equals == std::string::npos) {
      continue;
    }
    const std::string slot_text = Trim(std::string_view(line).substr(0, equals));
    const std::string name = Lower(Trim(std::string_view(line).substr(equals + 1)));
    if (slot_text.size() != 1 || slot_text[0] < '1' || slot_text[0] >= '1' + kMaxUsers) {
      continue;
    }
    const auto it = std::find_if(std::begin(kTypes), std::end(kTypes),
                                 [&](const ControllerType& t) { return Lower(t.name) == name; });
    if (it == std::end(kTypes)) {
      REXLOG_WARN("controllers: unknown type '{}' for slot {} in '{}', using Automatic", name,
                  slot_text, rex::string::PathToUTF8(file));
      continue;
    }
    types[slot_text[0] - '1'] = static_cast<u8>(it - std::begin(kTypes));
  }
  return types;
}

bool SaveSlotTypes(const std::filesystem::path& file, const SlotTypes& types) {
  std::error_code error;
  std::filesystem::create_directories(file.parent_path(), error);
  std::ofstream out(file, std::ios::trunc);
  out << "# rb3dx: what the game detects on each controller slot. Automatic is what the input\n"
         "# driver reports. The launcher writes this file.\n";
  for (u32 user = 0; user < kMaxUsers; ++user) {
    const u8 index = types[user] < std::size(kTypes) ? types[user] : 0;
    out << (user + 1) << " = " << kTypes[index].name << "\n";
  }
  if (!out) {
    REXLOG_ERROR("controllers: could not write '{}'", rex::string::PathToUTF8(file));
    return false;
  }
  return true;
}

void SetSlotTypes(const SlotTypes& types) {
  for (u32 user = 0; user < kMaxUsers; ++user) {
    const u8 index = types[user] < std::size(kTypes) ? types[user] : 0;
    g_slot_types[user].store(index);
    if (index) {
      REXLOG_INFO("controllers: slot {} is detected as {} (subtype {:#04x})", user + 1,
                  kTypes[index].name, kTypes[index].subtype);
    }
  }
}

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
  const auto info = input.GetPadInfo(0);
  return info && (info->type != rex::hid::PadType::kUnknown || info->vendor != 0);
}

void SetSlotActive(u32 user, bool active) {
  if (user >= kMaxUsers || g_slot_active[user].exchange(active) == active) {
    return;
  }
  if (active) {
    REXLOG_INFO("controllers: the game sees the controller on slot {}", user + 1);
  } else {
    REXLOG_INFO("controllers: the game no longer sees the controller on slot {}", user + 1);
  }
}

bool IsSlotActive(u32 user) { return user < kMaxUsers && g_slot_active[user].load(); }

bool SeenByGame(rex::hid::IInputSystem& input, u32 user) {
  if (!HasController(input, user)) {
    SetSlotActive(user, false);
    return false;
  }
  return g_slot_active[user].load();
}

void SetSlotType(u32 slot, u8 index) {
  if (slot >= kMaxUsers) {
    return;
  }
  index = index < std::size(kTypes) ? index : 0;
  g_slot_types[slot].store(index);
  REXLOG_INFO("controllers: slot {} is detected as {}", slot + 1,
              index ? kTypes[index].name : "what its driver reports");
}

std::optional<u32> AssignPad(u32 slot) {
  std::lock_guard lock(g_pad_mutex);
  for (u32 pad = 0; pad < kMaxUsers; ++pad) {
    if (g_pad_slot[pad] == slot) {
      return pad;
    }
  }
  for (u32 pad = 0; pad < kMaxUsers; ++pad) {
    if (!g_pad_slot[pad]) {
      g_pad_slot[pad] = slot;
      REXLOG_INFO("controllers: game pad {} (player {}) is controller slot {}", pad, pad + 1,
                  slot + 1);
      return pad;
    }
  }
  return std::nullopt;
}

std::optional<u32> ReleasePad(u32 slot) {
  std::lock_guard lock(g_pad_mutex);
  for (u32 pad = 0; pad < kMaxUsers; ++pad) {
    if (g_pad_slot[pad] == slot) {
      g_pad_slot[pad].reset();
      REXLOG_INFO("controllers: game pad {} (player {}) is free again", pad, pad + 1);
      return pad;
    }
  }
  return std::nullopt;
}

void SetPadOrder(std::span<const u32> slots) {
  std::lock_guard lock(g_pad_mutex);
  g_pad_slot = {};
  u32 pad = 0;
  for (const u32 slot : slots) {
    if (pad < kMaxUsers && slot < kMaxUsers) {
      g_pad_slot[pad] = slot;
      REXLOG_INFO("controllers: game pad {} (player {}) is controller slot {}", pad, pad + 1,
                  slot + 1);
      ++pad;
    }
  }
}

std::optional<u32> GamePadSlot(rex::hid::IInputSystem& input, u32 pad) {
  if (pad >= kMaxUsers) {
    return std::nullopt;
  }
  std::optional<u32> slot;
  {
    std::lock_guard lock(g_pad_mutex);
    slot = g_pad_slot[pad];
  }
  if (!slot || !SeenByGame(input, *slot)) {
    return std::nullopt;
  }
  return slot;
}

}  // namespace rb3dx
