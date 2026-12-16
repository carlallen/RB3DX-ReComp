// rb3dx - ReXGlue Recompiled Project

#include "instrument_detect.h"

#include <array>
#include <memory>
#include <string>

#if defined(__linux__)
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>
#endif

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

// The Santroller SubType the HID device at a path answers with, or 0.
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

#if defined(__linux__)

namespace fs = std::filesystem;

// What sysfs knows about the hardware behind an input device.
struct SysfsDevice {
  std::string hidraw;    // Such as /dev/hidraw3, or empty.
  fs::path descriptors;  // The descriptors of its USB device, or empty.
  u8 usb_interface = 0;
};

// Finds the hardware of an input device, from the input device's real folder in sysfs:
// <USB device>/<USB interface>/<HID device>/input/input<N>, without the HID device for xpad.
SysfsDevice FindSysfsDevice(fs::path dir) {
  SysfsDevice found;
  std::error_code error;
  for (; dir.has_relative_path(); dir = dir.parent_path()) {
    if (found.hidraw.empty()) {
      for (const auto& entry : fs::directory_iterator(dir / "hidraw", error)) {
        found.hidraw = "/dev/" + entry.path().filename().string();
      }
    }
    int number = 0;
    if (std::ifstream(dir / "bInterfaceNumber") >> std::hex >> number) {
      found.usb_interface = static_cast<u8>(number);
      found.descriptors = dir.parent_path() / "descriptors";
      break;
    }
  }
  return found;
}

// The device subtype in the USB descriptors of a Santroller controller, or 0. It is in one of two
// places, depending on how the controller acts:
// - As an Xbox 360 controller, which Linux's xpad driver handles: in the descriptor after the
//   interface, which xpad does not read (XBOX_ID_DESCRIPTOR in include/protocols/xinput.hpp).
// - As a HID device, since Santroller 10.8.53: after the endpoints, as 09 FF "SANT", the protocol
//   version, the SubType and the capabilities (docs/evdev.md).
u8 ReadSubtype(const std::vector<u8>& descriptors, u8 usb_interface) {
  constexpr u8 kTypeInterface = 0x04;
  constexpr u8 kTypeXbox360 = 0x21;
  constexpr std::array<u8, 3> kXbox360Class{0xFF, 0x5D, 0x01};
  constexpr std::array<u8, 7> kIdentity{0x09, 0xFF, 'S', 'A', 'N', 'T', 0x02};
  bool in_interface = false;
  bool xbox360 = false;
  // Each descriptor starts with its length and type.
  for (size_t at = 0; at + 2 <= descriptors.size();) {
    const size_t length = descriptors[at];
    if (length < 2 || length > descriptors.size() - at) {
      break;
    }
    const u8* descriptor = &descriptors[at];
    if (descriptor[1] == kTypeInterface && length >= 9) {
      in_interface = descriptor[2] == usb_interface;
      xbox360 = std::equal(kXbox360Class.begin(), kXbox360Class.end(), descriptor + 5);
    } else if (in_interface && xbox360 && descriptor[1] == kTypeXbox360 && length >= 5) {
      return descriptor[4];
    } else if (in_interface && length == 9 &&
               std::equal(kIdentity.begin(), kIdentity.end(), descriptor)) {
      return GameSubtype(descriptor[7]);
    }
    at += length;
  }
  return 0;
}

// The device subtype of a Santroller input device such as /dev/input/event5, or 0.
u8 SantrollerSubtype(const std::string& path) {
  std::error_code error;
  const fs::path dir =
      fs::canonical("/sys/class/input" / fs::path(path).filename() / "device", error);
  const SysfsDevice device = FindSysfsDevice(dir);
  // Every user can read the descriptors, so try them first.
  std::ifstream file(device.descriptors, std::ios::binary);
  const std::vector<u8> descriptors{std::istreambuf_iterator<char>(file), {}};
  if (const u8 subtype = ReadSubtype(descriptors, device.usb_interface)) {
    return subtype;
  }
  if (device.hidraw.empty()) {
    REXLOG_WARN("controllers: the Santroller controller {} has no type in its {} bytes of USB "
                "descriptors, and no HID device to ask",
                path, descriptors.size());
    return 0;
  }
  // Older firmware has to be asked, and by default only root can open the device for that.
  REXLOG_INFO("controllers: the firmware of a Santroller controller is older than 10.8.53, so "
              "asking its type needs write access to {}",
              device.hidraw);
  return GameSubtype(AskSantroller(device.hidraw.c_str()));
}

#else

// The device subtype of the Santroller controller that SDL has at a path, or 0.
u8 SantrollerSubtype(const std::string& path) { return GameSubtype(AskSantroller(path.c_str())); }

#endif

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
    const u8 subtype = SantrollerSubtype(path);
    const char* name = SDL_GetJoystickNameForID(id);
    REXLOG_INFO("controllers: slot {} is a Santroller controller, \"{}\", subtype {:#04x}",
                slot + 1, name ? name : "", subtype);
    return subtype;
  }
  return std::nullopt;
}

}  // namespace rb3dx
