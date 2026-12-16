// rb3dx - ReXGlue Recompiled Project

#include "instrument_detect.h"

#include <array>
#include <memory>
#include <string>

#include <SDL3/SDL_hidapi.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>

#include <rex/logging/log_category.h>

#include "controller_types.h"

namespace rb3dx {
namespace {

constexpr u16 kSantrollerVendor = 0x1209;
constexpr u16 kSantrollerProduct = 0x2883;
constexpr u8 kReportCapabilities = 0x10;

// The device subtype the game knows a Santroller SubType by, or 0 for one it does not know.
u8 GameSubtype(u8 santroller) {
  switch (santroller) {
    case 1: return kSubtypeGamepad;
    case 3: return kSubtypeGuitarAlternate;
    case 4: return kSubtypeGuitar;
    case 5:  // Guitar Hero drums.
    case 6: return kSubtypeDrums;
    case 16: return kSubtypeKeys;
    default: return 0;
  }
}

// The Santroller SubType the device at a path answers with, or 0.
u8 AskSantroller(const char* path) {
  const std::unique_ptr<SDL_hid_device, decltype(&SDL_hid_close)> device(SDL_hid_open_path(path),
                                                                         &SDL_hid_close);
  if (!device) {
    REXLOG_WARN("controllers: cannot ask a Santroller controller its type: {}", SDL_GetError());
    return 0;
  }
  const std::array<u8, 2> request{kReportCapabilities, 0};
  if (SDL_hid_write(device.get(), request.data(), request.size()) < 0) {
    REXLOG_WARN("controllers: cannot ask a Santroller controller its type: {}", SDL_GetError());
    return 0;
  }
  // Reports with its buttons can come before the answer.
  const u64 deadline = SDL_GetTicks() + 100;
  for (u64 now = SDL_GetTicks(); now < deadline; now = SDL_GetTicks()) {
    std::array<u8, 64> report{};
    const int size = SDL_hid_read_timeout(device.get(), report.data(), report.size(),
                                          static_cast<int>(deadline - now));
    if (size < 0) {
      break;
    }
    if (size >= 2 && report[0] == kReportCapabilities) {
      return report[1];
    }
  }
  REXLOG_WARN("controllers: a Santroller controller did not say its type");
  return 0;
}

}  // namespace

std::optional<u8> AskSubtype(u32 slot) {
  int count = 0;
  const std::unique_ptr<SDL_JoystickID, decltype(&SDL_free)> ids(SDL_GetJoysticks(&count),
                                                                 &SDL_free);
  for (int i = 0; ids && i < count; ++i) {
    const SDL_JoystickID id = ids.get()[i];
    // The SDK's SDL driver numbers the controllers by slot.
    if (SDL_GetJoystickPlayerIndexForID(id) != static_cast<int>(slot)) {
      continue;
    }
    const char* path = SDL_GetJoystickPathForID(id);
    if (!path || SDL_GetJoystickVendorForID(id) != kSantrollerVendor ||
        SDL_GetJoystickProductForID(id) != kSantrollerProduct) {
      return 0;
    }
    const u8 santroller = AskSantroller(std::string(path).c_str());
    const u8 subtype = GameSubtype(santroller);
    REXLOG_INFO("controllers: slot {} is a Santroller controller of type {}, subtype {:#04x}",
                slot + 1, santroller, subtype);
    return subtype;
  }
  return std::nullopt;
}

}  // namespace rb3dx
