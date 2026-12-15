// rb3dx - ReXGlue Recompiled Project
//
// The controller setup overlay: when a controller first presses A, a window asks what kind of
// controller it is, with the types of the launcher branch (src/controller_types.h). The player
// picks with up and down (the d-pad, or the strum bar on a guitar) and A, or B to cancel. The
// game does not see the controller until then, so the presses made here never reach it.
//
// The overlay does not take exclusive input: the SDK reads every pad as neutral while a dialog
// holds it, which would hide this controller from the overlay too. The other controllers keep
// playing meanwhile.
//
// The controllers are read on a thread of this file's own, never while the overlay draws. Reading
// them on the UI thread deadlocks once the game reads the same controller: the game's read holds
// the input system and waits for the UI thread, while the UI thread waits for the input system.
// The poll thread and the overlay share the state under a mutex, and neither calls the input
// system while holding it.

#include "controller_setup.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>

#include <imgui.h>

#include <rex/hid/input_system.h>
#include <rex/hid/pad.h>
#include <rex/logging/log_category.h>
#include <rex/ui/ui_system.h>

#include "controller_types.h"
#include "profiles.h"

namespace rb3dx {
namespace {

using rex::hid::IInputSystem;

class ControllerSetup {
 public:
  explicit ControllerSetup(IInputSystem& input) : input_(input) {
    // A button held when the setup starts, such as the one that started the program, does not
    // count as a press.
    for (u32 user = 0; user < kMaxUsers; ++user) {
      const auto reading = input_.GetState(user);
      slots_[user].held = reading ? reading->state.buttons : 0;
    }
    thread_ = std::jthread([this](std::stop_token stop) { Run(stop); });
  }

  // Draws a picker for each controller that has one open. UI thread. Never calls the input
  // system.
  void Draw(ImGuiIO& io) {
    std::lock_guard lock(mutex_);
    for (u32 user = 0; user < kMaxUsers; ++user) {
      if (slots_[user].stage == Stage::kPicking) {
        DrawPicker(io, user);
      }
    }
  }

 private:
  enum class Stage {
    kWaiting,    // The game does not see it. Pressing A opens the picker.
    kPicking,    // The picker is open.
    kReleasing,  // Picked. The game sees it once every button is up, so it never sees that A.
    kReady,      // The game sees it.
  };

  struct Slot {
    Stage stage = Stage::kWaiting;
    u16 held = 0;                           // Buttons down at the last poll.
    u8 driver_subtype = kSubtypeGamepad;    // What the input driver reports.
    size_t highlighted = 0;                 // Index into ControllerTypes().
    size_t picked = 0;
  };

  // What one poll read from the input system, taken without the mutex.
  struct Reading {
    bool present = false;
    u16 buttons = 0;
    u8 subtype = kSubtypeGamepad;
  };

  void Run(std::stop_token stop) {
    using namespace std::chrono_literals;
    while (!stop.stop_requested()) {
      std::array<Reading, kMaxUsers> readings;
      for (u32 user = 0; user < kMaxUsers; ++user) {
        Reading& r = readings[user];
        r.present = HasController(input_, user);
        if (!r.present) {
          continue;
        }
        const auto state = input_.GetState(user);
        r.buttons = state ? state->state.buttons : 0;
        const auto caps = input_.GetCapabilities(user);
        r.subtype = caps ? caps->subtype : kSubtypeGamepad;
      }
      {
        std::lock_guard lock(mutex_);
        for (u32 user = 0; user < kMaxUsers; ++user) {
          Update(user, readings[user]);
        }
      }
      std::this_thread::sleep_for(8ms);
    }
  }

  // Runs with mutex_ held.
  void Update(u32 user, const Reading& reading) {
    using namespace rex::hid;
    Slot& slot = slots_[user];
    if (!reading.present) {
      if (slot.stage != Stage::kWaiting) {
        REXLOG_INFO("controllers: the controller on slot {} is gone", user + 1);
        slot.stage = Stage::kWaiting;
        SetSlotReady(user, false);
      }
      slot.held = 0;
      return;
    }
    slot.driver_subtype = reading.subtype;
    const u16 pressed = reading.buttons & ~slot.held;
    slot.held = reading.buttons;

    switch (slot.stage) {
      case Stage::kWaiting:
        if (pressed & kPadA) {
          slot.stage = Stage::kPicking;
          slot.highlighted = FirstAllowed(user);
          REXLOG_INFO("controllers: slot {} pressed A, asking what it is", user + 1);
        }
        break;
      case Stage::kPicking:
        if (pressed & kPadB) {
          slot.stage = Stage::kWaiting;
        } else if (pressed & kPadA) {
          Pick(user, slot.highlighted);
        } else if (pressed & (kPadDPadDown | kPadDPadRight)) {
          Move(user, +1);
        } else if (pressed & (kPadDPadUp | kPadDPadLeft)) {
          Move(user, -1);
        }
        break;
      case Stage::kReleasing:
        if (reading.buttons == 0) {
          slot.stage = Stage::kReady;
          SetSlotReady(user, true, static_cast<u8>(slot.picked));
        }
        break;
      case Stage::kReady:
        break;
    }
  }

  // The subtype the game would see on a slot with a type: the type's, or for Automatic what the
  // input driver reports. Runs with mutex_ held.
  u8 SubtypeFor(u32 user, size_t type_index) const {
    const auto types = ControllerTypes();
    if (type_index && type_index < types.size()) {
      return types[type_index].subtype;
    }
    return slots_[user].driver_subtype;
  }

  // Why a type cannot be picked on a slot, or empty when it can. The game takes one gamepad and
  // one drum kit at most, so another controller already set up as one of those blocks it.
  // Runs with mutex_ held.
  std::string Blocked(u32 user, size_t type_index) const {
    const u8 subtype = SubtypeFor(user, type_index);
    if (subtype != kSubtypeGamepad && subtype != kSubtypeDrums) {
      return {};
    }
    for (u32 other = 0; other < kMaxUsers; ++other) {
      const Stage stage = slots_[other].stage;
      if (other == user || (stage != Stage::kReleasing && stage != Stage::kReady)) {
        continue;
      }
      if (SubtypeFor(other, slots_[other].picked) == subtype) {
        return std::format("controller {} is already {}", other + 1,
                           subtype == kSubtypeDrums ? "the drums" : "the gamepad");
      }
    }
    return {};
  }

  size_t FirstAllowed(u32 user) const {
    const size_t count = ControllerTypes().size();
    for (size_t i = 0; i < count; ++i) {
      if (Blocked(user, i).empty()) {
        return i;
      }
    }
    return 0;
  }

  void Move(u32 user, int step) {
    const size_t count = ControllerTypes().size();
    size_t index = slots_[user].highlighted;
    for (size_t tries = 0; tries < count; ++tries) {
      index = (index + count + step) % count;
      if (Blocked(user, index).empty()) {
        slots_[user].highlighted = index;
        return;
      }
    }
  }

  void Pick(u32 user, size_t type_index) {
    if (!Blocked(user, type_index).empty()) {
      return;
    }
    slots_[user].picked = type_index;
    slots_[user].stage = Stage::kReleasing;
  }

  std::string Label(u32 user, size_t type_index) const {
    if (type_index == 0) {
      return std::format("Automatic ({})", SubtypeName(slots_[user].driver_subtype));
    }
    return ControllerTypes()[type_index].name;
  }

  // Runs with mutex_ held.
  void DrawPicker(ImGuiIO& io, u32 user) {
    // One window per controller, side by side in the order of the slots.
    const float x = io.DisplaySize.x * (static_cast<float>(user) + 0.5f) / kMaxUsers;
    ImGui::SetNextWindowPos(ImVec2(x, io.DisplaySize.y * 0.5f), ImGuiCond_Always,
                            ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(320.0f, io.DisplaySize.x / kMaxUsers - 12.0f), 0.0f),
                             ImGuiCond_Always);
    // NoNav, so the d-pad moves only this picker's highlight.
    constexpr ImGuiWindowFlags kFlags =
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
        ImGuiWindowFlags_NoFocusOnAppearing;
    const std::string title = std::format("Controller {}###controller_setup_{}", user + 1, user);
    if (ImGui::Begin(title.c_str(), nullptr, kFlags)) {
      ImGui::TextWrapped("What kind of controller is this?");
      ImGui::Spacing();
      Slot& slot = slots_[user];
      const size_t count = ControllerTypes().size();
      for (size_t i = 0; i < count; ++i) {
        ImGui::PushID(static_cast<int>(i));
        const std::string blocked = Blocked(user, i);
        const std::string label = Label(user, i);
        ImGui::BeginDisabled(!blocked.empty());
        if (ImGui::Selectable(label.c_str(), slot.highlighted == i) &&
            slot.stage == Stage::kPicking) {
          slot.highlighted = i;
          Pick(user, i);
        }
        ImGui::EndDisabled();
        if (!blocked.empty()) {
          ImGui::Indent();
          ImGui::TextDisabled("(%s)", blocked.c_str());
          ImGui::Unindent();
        }
        ImGui::PopID();
      }
      ImGui::Spacing();
      ImGui::Separator();
      ImGui::TextWrapped("Up/down or strum to choose, A (green) to confirm, B (red) to cancel.");
    }
    ImGui::End();
  }

  IInputSystem& input_;
  std::mutex mutex_;
  std::array<Slot, kMaxUsers> slots_{};
  std::jthread thread_;  // Last, so it stops before the state it uses goes away.
};

// The dialog the UI system draws. It owns the setup, so the poll thread stops with it.
class ControllerSetupOverlay final : public rex::ui::DialogBase {
 public:
  explicit ControllerSetupOverlay(IInputSystem& input) : setup_(input) {}

  bool Draw(ImGuiIO& io) override {
    setup_.Draw(io);
    return true;  // Stays for the whole session.
  }

 private:
  ControllerSetup setup_;
};

}  // namespace

void StartControllerSetup() {
  rex::ui::IUISystem* ui = REX_UI();
  IInputSystem* input = REX_INPUT();
  if (!ui || !input) {
    // Without the overlay nobody could pick a type, so show every slot as the driver reports it.
    REXLOG_ERROR("controllers: no UI or input system, every controller is shown as detected");
    for (u32 user = 0; user < kMaxUsers; ++user) {
      SetSlotReady(user, true, 0);
    }
    return;
  }
  ui->PostTask([ui, input] { ui->AddDialog(std::make_unique<ControllerSetupOverlay>(*input)); });
  REXLOG_INFO("controllers: press A on a controller to set it up");
}

}  // namespace rb3dx
