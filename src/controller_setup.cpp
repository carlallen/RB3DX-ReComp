// rb3dx - ReXGlue Recompiled Project

#include "controller_setup.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <deque>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include <rex/app/app.h>
#include <rex/hid/input_system.h>
#include <rex/hid/pad.h>
#include <rex/logging/log_category.h>
#include <rex/ui/ui_system.h>

#include "controller_types.h"
#include "profiles.h"
#include "xam_users.h"

namespace rb3dx {

using rex::hid::IInputSystem;

class ControllerSetup::Dialog final : public rex::ui::DialogBase {
 public:
  Dialog(IInputSystem& input, ProfileStore& profiles, std::filesystem::path types_file)
      : input_(input),
        profiles_(profiles),
        types_file_(std::move(types_file)),
        saved_types_(LoadSlotTypes(types_file_)) {
    // Presses made before the game started do not open the setup.
    for (u32 slot = 0; slot < kMaxUsers; ++slot) {
      (void)input_.TakePadPresses(slot);
    }
  }

  bool Draw(ImGuiIO& io) override {
    Poll();
    if (current_) {
      DrawSetup(io);
    }
    return true;
  }

 private:
  // A controller being set up.
  struct Setup {
    u32 slot = 0;
    std::optional<size_t> profile;  // Nothing for a guest.
    u8 type = 0;                    // Index into ControllerTypes().
    std::string message;
  };

  void Poll() {
    using namespace rex::hid;
    std::array<u16, kMaxUsers> presses{};
    for (u32 slot = 0; slot < kMaxUsers; ++slot) {
      const auto taken = input_.TakePadPresses(slot);
      presses[slot] = taken ? *taken : 0;
      if (!HasController(input_, slot)) {
        Unplugged(slot);
        continue;
      }
      // A controller the game does not see yet asks to be set up with A.
      if (!IsSlotActive(slot) && (presses[slot] & kPadA) && !IsWaiting(slot)) {
        waiting_.push_back(slot);
        presses[slot] &= ~kPadA;  // The press that opens the setup does not confirm it.
      }
    }
    if (!current_ && !waiting_.empty()) {
      Open(waiting_.front());
      waiting_.pop_front();
    }
    if (current_) {
      Navigate(presses[current_->slot]);
    }
  }

  bool IsWaiting(u32 slot) const {
    return (current_ && current_->slot == slot) ||
           std::find(waiting_.begin(), waiting_.end(), slot) != waiting_.end();
  }

  // A controller that is gone: its setup closes, or its player leaves the game.
  void Unplugged(u32 slot) {
    if (current_ && current_->slot == slot) {
      current_.reset();
    }
    waiting_.erase(std::remove(waiting_.begin(), waiting_.end(), slot), waiting_.end());
    SetSlotActive(slot, false);
    if (const std::optional<u32> pad = ReleasePad(slot)) {
      if (GetSignIn(*pad)) {
        SetSignIn(*pad, std::nullopt);
        NotifySignInChanged();
      }
    }
  }

  void Open(u32 slot) {
    current_ = Setup{.slot = slot, .type = saved_types_[slot]};
    current_->profile = NextFree(std::nullopt, +1);
  }

  void Navigate(u16 pressed) {
    using namespace rex::hid;
    if (pressed & kPadB) {
      current_.reset();
    } else if (pressed & (kPadA | kPadStart)) {
      Confirm();
    } else if (pressed & kPadDPadDown) {
      current_->profile = NextFree(current_->profile, +1);
    } else if (pressed & kPadDPadUp) {
      current_->profile = NextFree(current_->profile, -1);
    } else if (pressed & kPadDPadRight) {
      CycleType(+1);
    } else if (pressed & kPadDPadLeft) {
      CycleType(-1);
    }
  }

  // Whether another player has the profile.
  bool IsTaken(size_t profile) const {
    for (u32 user = 0; user < kMaxUsers; ++user) {
      const std::optional<Profile> signed_in = GetSignIn(user);
      if (signed_in && signed_in->xuid == profiles_.List()[profile].xuid) {
        return true;
      }
    }
    return false;
  }

  // Steps through the free profiles, with the guest (nothing) after the last one.
  std::optional<size_t> NextFree(std::optional<size_t> from, int step) const {
    const size_t count = profiles_.List().size();
    const size_t choices = count + 1;  // The last choice is the guest.
    size_t index = from ? *from : count;
    for (size_t tries = 0; tries < choices; ++tries) {
      index = (index + choices + step) % choices;
      if (index == count) {
        return std::nullopt;
      }
      if (!IsTaken(index)) {
        return index;
      }
    }
    return std::nullopt;
  }

  void CycleType(int step) {
    const size_t count = ControllerTypes().size();
    current_->type = static_cast<u8>((current_->type + count + step) % count);
  }

  // The subtype the game sees on a slot with a type choice.
  u8 EffectiveSubtype(u32 slot, u8 type) {
    const auto types = ControllerTypes();
    if (type && type < types.size()) {
      return types[type].subtype;
    }
    const auto caps = input_.GetCapabilities(slot);
    return caps ? caps->subtype : 0x01;
  }

  // Why the controller cannot join with its choices, or empty when it can.
  std::string Problem() {
    constexpr u8 kGamepad = 0x01;
    constexpr u8 kDrums = 0x08;
    const u8 mine = EffectiveSubtype(current_->slot, current_->type);
    if (mine != kGamepad && mine != kDrums) {
      return {};
    }
    for (u32 slot = 0; slot < kMaxUsers; ++slot) {
      if (slot == current_->slot || !SeenByGame(input_, slot)) {
        continue;
      }
      const ControllerType* type = GetSlotType(slot);
      const auto caps = input_.GetCapabilities(slot);
      const u8 theirs = type ? type->subtype : (caps ? caps->subtype : 0x01);
      if (theirs == mine) {
        return mine == kGamepad ? "Another player already plays with a gamepad."
                                : "Another player already plays the drums.";
      }
    }
    return {};
  }

  void Confirm() {
    std::string problem = Problem();
    if (!problem.empty()) {
      current_->message = std::move(problem);
      return;
    }
    if (current_->profile && IsTaken(*current_->profile)) {
      current_->message = "Another player has that profile.";
      return;
    }
    const u32 slot = current_->slot;
    const std::optional<u32> pad = AssignPad(slot);
    if (!pad) {
      current_->message = "Four players are already playing.";
      return;
    }
    SetSlotType(slot, current_->type);
    saved_types_[slot] = current_->type;
    SaveSlotTypes(types_file_, saved_types_);
    if (current_->profile) {
      SetSignIn(*pad, profiles_.List()[*current_->profile]);
    } else {
      SetSignIn(*pad, std::nullopt);
    }
    SetSlotActive(slot, true);
    NotifySignInChanged();
    current_.reset();
  }

  void DrawSetup(ImGuiIO& io) {
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(520.0f, 0.0f), ImGuiCond_Always);
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                                        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("New controller", nullptr, kFlags)) {
      const u32 slot = current_->slot;
      const auto caps = input_.GetCapabilities(slot);
      ImGui::Text("Controller %u: %s", slot + 1, SubtypeName(caps ? caps->subtype : 0x01));
      ImGui::TextDisabled(
          "D-pad up and down: profile. Left and right: instrument. A: play. B: cancel.");
      ImGui::Spacing();
      DrawProfileCombo();
      DrawTypeCombo(caps ? caps->subtype : 0x01);
      DrawNewProfile();
      if (!current_->message.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", current_->message.c_str());
        ImGui::PopTextWrapPos();
      }
      ImGui::Spacing();
      if (ImGui::Button("Play", ImVec2(250.0f, 36.0f))) {
        Confirm();
      }
      ImGui::SameLine();
      if (ImGui::Button("Cancel", ImVec2(-1.0f, 36.0f))) {
        current_.reset();
      }
    }
    ImGui::End();
  }

  void DrawProfileCombo() {
    if (!current_) {
      return;
    }
    const auto& list = profiles_.List();
    const char* shown = current_->profile ? list[*current_->profile].name.c_str() : "Guest";
    ImGui::SetNextItemWidth(260.0f);
    if (ImGui::BeginCombo("Profile", shown)) {
      for (size_t i = 0; i < list.size(); ++i) {
        if (ImGui::Selectable(list[i].name.c_str(), current_->profile == i,
                              IsTaken(i) ? ImGuiSelectableFlags_Disabled : 0)) {
          current_->profile = i;
        }
      }
      if (ImGui::Selectable("Guest", !current_->profile)) {
        current_->profile.reset();
      }
      ImGui::EndCombo();
    }
  }

  void DrawTypeCombo(u8 reported) {
    if (!current_) {
      return;
    }
    const auto types = ControllerTypes();
    const std::string automatic = std::format("Automatic ({})", SubtypeName(reported));
    const auto label = [&](size_t index) {
      return index ? std::string(types[index].name) : automatic;
    };
    ImGui::SetNextItemWidth(260.0f);
    if (ImGui::BeginCombo("Instrument", label(current_->type).c_str())) {
      for (size_t index = 0; index < types.size(); ++index) {
        if (ImGui::Selectable(label(index).c_str(), index == current_->type)) {
          current_->type = static_cast<u8>(index);
        }
      }
      ImGui::EndCombo();
    }
  }

  void DrawNewProfile() {
    if (!current_) {
      return;
    }
    ImGui::SetNextItemWidth(260.0f);
    const bool enter = ImGui::InputTextWithHint("##new", "New profile name", new_name_,
                                                sizeof(new_name_),
                                                ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (ImGui::Button("Add profile") || enter) {
      const std::string error = profiles_.CheckName(new_name_);
      if (error.empty()) {
        current_->profile = profiles_.Create(new_name_);
        new_name_[0] = '\0';
        current_->message.clear();
      } else {
        current_->message = error;
      }
    }
  }

  IInputSystem& input_;
  ProfileStore& profiles_;
  std::filesystem::path types_file_;
  SlotTypes saved_types_;
  std::optional<Setup> current_;
  std::deque<u32> waiting_;
  char new_name_[kMaxNameLength + 1] = {};
};

struct ControllerSetup::Shown {
  rex::ScopeGuard guard;
};

ControllerSetup::ControllerSetup(rex::app::App& app, ProfileStore& profiles,
                                 std::filesystem::path types_file)
    : dialog_(std::make_unique<Dialog>(app.GetInput(), profiles, std::move(types_file))),
      shown_(std::make_unique<Shown>(Shown{app.GetUI().AddDialog(*dialog_)})) {
  REXLOG_INFO("controllers: press A on a controller to set it up");
}

ControllerSetup::~ControllerSetup() = default;

}  // namespace rb3dx
