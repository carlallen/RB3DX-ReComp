// rb3dx - ReXGlue Recompiled Project
//
// The launcher: before the game starts, each player presses A on their controller to join and
// picks a profile. The slot their controller sits in becomes their user in the game, the same as
// on a console, so the launcher only has to note which slot pressed A.

#include "launcher.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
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

namespace rb3dx {
namespace {

using rex::hid::IInputSystem;

class LauncherDialog final : public rex::ui::DialogBase {
 public:
  LauncherDialog(IInputSystem& input, ProfileStore& profiles, const SlotTypes& types)
      : input_(input), profiles_(profiles), types_(types) {
    // Presses made before the launcher showed, such as the one that started the program, do not
    // join anyone.
    for (u32 user = 0; user < kMaxUsers; ++user) {
      (void)input_.TakePadPresses(user);
    }
  }

  bool Done() const { return done_; }

  const SlotTypes& Types() const { return types_; }

  // The controller slots that joined, in the order they joined. Player 1 is the first.
  std::vector<u32> Players() const {
    std::vector<u32> players;
    for (u32 user = 0; user < kMaxUsers; ++user) {
      if (slots_[user].profile) {
        players.push_back(user);
      }
    }
    std::sort(players.begin(), players.end(),
              [this](u32 a, u32 b) { return slots_[a].joined < slots_[b].joined; });
    return players;
  }

  // The game pads: the players in join order, then the other listed controllers.
  std::vector<u32> PadOrder() {
    std::vector<u32> order = Players();
    for (u32 user = 0; user < kMaxUsers; ++user) {
      if (!slots_[user].profile && Listed(user)) {
        order.push_back(user);
      }
    }
    return order;
  }

  // The sign-ins by game pad: player 1 is user 0, and so on.
  SignIns Result() const {
    SignIns sign_ins;
    const std::vector<u32> players = Players();
    for (size_t pad = 0; pad < players.size(); ++pad) {
      sign_ins[pad] = profiles_.List()[*slots_[players[pad]].profile];
    }
    return sign_ins;
  }

  bool Draw(ImGuiIO& io) override {
    PollPads();

    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(780.0f, 0.0f), ImGuiCond_Always);
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                                        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("Rock Band 3: who's playing?", nullptr, kFlags)) {
      ImGui::TextWrapped(
          "A controller shows up here, and in the game, once it presses a button. Press A (green) "
          "on your controller to join. Change your profile with the d-pad or the "
          "strum bar, leave with B (red), and press Start to play.");
      ImGui::Spacing();
      DrawSlots();
      ImGui::Separator();
      DrawProfiles();
      ImGui::Separator();
      DrawPlay();
    }
    ImGui::End();
    return true;
  }

 private:
  struct Slot {
    std::optional<size_t> profile;  // Joined when set.
    u32 joined = 0;                 // When it joined, to order the players.
  };

  // The player number of a joined slot, from 1.
  size_t PlayerNumber(u32 user) const {
    const std::vector<u32> players = Players();
    return std::find(players.begin(), players.end(), user) - players.begin() + 1;
  }

  // A controller is listed, and seen by the game, once it has pressed a button.
  bool Listed(u32 user) { return SeenByGame(input_, user); }

  bool IsTaken(size_t profile, u32 except_user) const {
    for (u32 user = 0; user < kMaxUsers; ++user) {
      if (user != except_user && slots_[user].profile == profile) {
        return true;
      }
    }
    return false;
  }

  // The next profile no other player holds, going forward or back from `from`.
  std::optional<size_t> NextFree(u32 user, std::optional<size_t> from, int step) const {
    const size_t count = profiles_.List().size();
    if (!count) {
      return std::nullopt;
    }
    size_t index = from ? *from : (step > 0 ? count - 1 : 0);
    for (size_t tries = 0; tries < count; ++tries) {
      index = (index + count + step) % count;
      if (!IsTaken(index, user)) {
        return index;
      }
    }
    return std::nullopt;
  }

  void Join(u32 user) {
    if (auto profile = NextFree(user, std::nullopt, +1)) {
      slots_[user].profile = profile;
      slots_[user].joined = ++join_count_;
      message_.clear();
    } else {
      message_ = "Every profile is already playing. Add a profile below first.";
    }
  }

  void Cycle(u32 user, int step) {
    if (auto profile = NextFree(user, slots_[user].profile, step)) {
      slots_[user].profile = profile;
    }
  }

  void PollPads() {
    using namespace rex::hid;
    for (u32 user = 0; user < kMaxUsers; ++user) {
      const auto presses = input_.TakePadPresses(user);
      if (!HasController(input_, user)) {
        SetSlotActive(user, false);
        slots_[user].profile.reset();
        continue;
      }
      if (!presses || !*presses) {
        continue;
      }
      SetSlotActive(user, true);
      const u16 pressed = *presses;
      Slot& slot = slots_[user];
      if (!slot.profile) {
        if (pressed & (kPadA | kPadStart)) {
          Join(user);
        }
        continue;
      }
      if (pressed & kPadB) {
        slot.profile.reset();
      } else if (pressed & (kPadDPadDown | kPadDPadRight)) {
        Cycle(user, +1);
      } else if (pressed & (kPadDPadUp | kPadDPadLeft)) {
        Cycle(user, -1);
      } else if (pressed & kPadStart) {
        Play();
      }
    }
  }

  void DrawSlots() {
    if (!ImGui::BeginTable("slots", 4, ImGuiTableFlags_SizingStretchProp)) {
      return;
    }
    ImGui::TableSetupColumn("Controller", ImGuiTableColumnFlags_WidthFixed, 150.0f);
    ImGui::TableSetupColumn("Profile", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("Game detects it as", ImGuiTableColumnFlags_WidthFixed, 190.0f);
    ImGui::TableSetupColumn("##button", ImGuiTableColumnFlags_WidthFixed, 80.0f);
    ImGui::TableHeadersRow();
    bool any = false;
    for (u32 user = 0; user < kMaxUsers; ++user) {
      if (!Listed(user)) {
        continue;
      }
      any = true;
      const bool present = true;
      ImGui::PushID(static_cast<int>(user));
      ImGui::TableNextRow();
      Slot& slot = slots_[user];

      ImGui::TableNextColumn();
      ImGui::AlignTextToFramePadding();
      const auto caps = input_.GetCapabilities(user);
      const char* device = SubtypeName(caps ? caps->subtype : 0x01);
      if (slot.profile) {
        ImGui::Text("Player %zu: %s", PlayerNumber(user), device);
      } else {
        ImGui::TextDisabled("%s", device);
      }

      ImGui::TableNextColumn();
      if (slot.profile) {
        ImGui::SetNextItemWidth(-1.0f);
        const auto& list = profiles_.List();
        if (ImGui::BeginCombo("##profile", list[*slot.profile].name.c_str())) {
          for (size_t i = 0; i < list.size(); ++i) {
            const bool taken = IsTaken(i, user);
            if (ImGui::Selectable(list[i].name.c_str(), slot.profile == i,
                                  taken ? ImGuiSelectableFlags_Disabled : 0)) {
              slot.profile = i;
            }
          }
          ImGui::EndCombo();
        }
      } else if (present) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("Press A to join");
      }

      ImGui::TableNextColumn();
      DrawTypeCombo(user);

      ImGui::TableNextColumn();
      if (slot.profile) {
        if (ImGui::Button("Leave", ImVec2(-1.0f, 0.0f))) {
          slot.profile.reset();
        }
      } else if (present) {
        if (ImGui::Button("Join", ImVec2(-1.0f, 0.0f))) {
          Join(user);
        }
      }
      ImGui::PopID();
    }
    ImGui::EndTable();
    if (!any) {
      ImGui::TextDisabled("Press a button on a controller to add it.");
    }
  }

  // Automatic shows what the input driver reports, such as "Automatic (Controller)".
  void DrawTypeCombo(u32 user) {
    const auto caps = input_.GetCapabilities(user);
    const std::string automatic =
        std::format("Automatic ({})", SubtypeName(caps ? caps->subtype : 0x01));
    const auto types = ControllerTypes();
    const auto label = [&](size_t index) {
      return index ? std::string(types[index].name) : automatic;
    };
    const size_t current = types_[user] < types.size() ? types_[user] : 0;
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::BeginCombo("##type", label(current).c_str())) {
      for (size_t index = 0; index < types.size(); ++index) {
        if (ImGui::Selectable(label(index).c_str(), index == current)) {
          types_[user] = static_cast<u8>(index);
        }
      }
      ImGui::EndCombo();
    }
  }

  void DrawProfiles() {
    ImGui::TextUnformatted("Profiles");
    const auto& list = profiles_.List();
    for (size_t i = 0; i < list.size(); ++i) {
      ImGui::PushID(static_cast<int>(i));
      if (renaming_ == i) {
        ImGui::SetNextItemWidth(220.0f);
        const bool enter = ImGui::InputText("##rename", rename_buffer_, sizeof(rename_buffer_),
                                            ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if (ImGui::Button("Save") || enter) {
          const std::string error = profiles_.CheckName(rename_buffer_, i);
          if (error.empty()) {
            profiles_.Rename(i, rename_buffer_);
            renaming_.reset();
            message_.clear();
          } else {
            message_ = error;
          }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
          renaming_.reset();
          message_.clear();
        }
      } else {
        ImGui::AlignTextToFramePadding();
        ImGui::BulletText("%s", list[i].name.c_str());
        ImGui::SameLine(260.0f);
        if (ImGui::SmallButton("Rename")) {
          renaming_ = i;
          std::snprintf(rename_buffer_, sizeof(rename_buffer_), "%s", list[i].name.c_str());
        }
      }
      ImGui::PopID();
    }

    ImGui::SetNextItemWidth(220.0f);
    const bool enter = ImGui::InputTextWithHint("##new", "New profile name", new_buffer_,
                                                sizeof(new_buffer_),
                                                ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (ImGui::Button("Add profile") || enter) {
      const std::string error = profiles_.CheckName(new_buffer_);
      if (error.empty()) {
        profiles_.Create(new_buffer_);
        new_buffer_[0] = '\0';
        message_.clear();
      } else {
        message_ = error;
      }
    }
    if (!message_.empty()) {
      ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.3f, 1.0f), "%s", message_.c_str());
    }
  }

  // The subtype the game will see on a slot: the chosen type, or what the driver reports.
  u8 EffectiveSubtype(u32 user) {
    const auto types = ControllerTypes();
    if (types_[user] && types_[user] < types.size()) {
      return types[types_[user]].subtype;
    }
    const auto caps = input_.GetCapabilities(user);
    return caps ? caps->subtype : 0x01;
  }

  // Why the controllers cannot start the game, or empty when they can. Every listed controller
  // counts, joined or not, because the game sees all of them.
  std::string SetupProblem() {
    constexpr u8 kGamepad = 0x01;
    constexpr u8 kDrums = 0x08;
    int gamepads = 0, drums = 0;
    for (u32 user = 0; user < kMaxUsers; ++user) {
      if (!Listed(user)) {
        continue;
      }
      const u8 subtype = EffectiveSubtype(user);
      gamepads += subtype == kGamepad;
      drums += subtype == kDrums;
    }
    std::string problem;
    if (gamepads > 1) {
      problem = std::format("{} controllers are detected as Gamepad. Only one can be.", gamepads);
    }
    if (drums > 1) {
      problem += problem.empty() ? "" : " ";
      problem += std::format("{} controllers are detected as Drums. Only one can be.", drums);
    }
    if (!problem.empty()) {
      problem += " Change \"Game detects it as\", or unplug a controller.";
    }
    const bool anyone = std::any_of(slots_.begin(), slots_.end(),
                                    [](const Slot& slot) { return slot.profile.has_value(); });
    if (!anyone) {
      problem += problem.empty() ? "" : " ";
      problem += "Nobody has joined. Press A on a controller to join with a profile.";
    }
    return problem;
  }

  void DrawPlay() {
    const std::string problem = SetupProblem();
    if (!problem.empty()) {
      ImGui::PushTextWrapPos(0.0f);
      ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", problem.c_str());
      ImGui::PopTextWrapPos();
    }
    ImGui::BeginDisabled(!problem.empty());
    if (ImGui::Button("Play", ImVec2(-1.0f, 40.0f))) {
      Play();
    }
    ImGui::EndDisabled();
  }

  void Play() {
    if (!SetupProblem().empty()) {
      return;  // Start on a controller does nothing while the setup is not valid.
    }
    done_ = true;
  }

  IInputSystem& input_;
  ProfileStore& profiles_;
  SlotTypes types_;
  std::array<Slot, kMaxUsers> slots_{};
  u32 join_count_ = 0;
  std::optional<size_t> renaming_;
  char rename_buffer_[kMaxNameLength + 1] = {};
  char new_buffer_[kMaxNameLength + 1] = {};
  std::string message_;
  bool done_ = false;
};

}  // namespace

bool RunLauncher(rex::app::App& app, ProfileStore& profiles,
                 const std::filesystem::path& types_file) {
  LauncherDialog dialog(app.GetInput(), profiles, LoadSlotTypes(types_file));
  {
    rex::ScopeGuard shown = app.GetUI().AddDialog(dialog);
    while (!dialog.Done()) {
      if (!app.RunFrame()) {
        return false;
      }
    }
  }
  SetSignIns(dialog.Result());
  SetPadOrder(dialog.PadOrder());
  SetSlotTypes(dialog.Types());
  SaveSlotTypes(types_file, dialog.Types());
  return true;
}

}  // namespace rb3dx
