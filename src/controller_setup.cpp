// rb3dx - ReXGlue Recompiled Project
//
// The controller overlay. It shows two kinds of window, drawn like the game's own dialogs
// (src/game_dialog.h):
//
// - The type picker: when a controller first presses A, a window asks what kind of controller it
//   is, with the types of the launcher branch (src/controller_types.h). The player picks with up
//   and down (the d-pad, or the strum bar on a guitar) and A, or B to cancel. The game does not
//   see the controller until then, so the presses made here never reach it. Pressing A also
//   makes the controller a player: the first one to press A is player 1 (game pad 0), the next
//   player 2, and so on (see AssignPad). A controller that cancels or disconnects frees its
//   number for the next one.
// - The sign-in window, which "New Profile" in the game's profile menu (src/profile_menu.cpp) and
//   the sign-in buttons of other menus open (XamShowSigninUI). It shows for the player who pressed
//   the button, taken to be the set up controller that last pressed a button. The player picks a
//   profile or "Not signed in" with up and down and A, or keeps the current sign-in with B. The
//   game reads no buttons while it is open. Profiles can be added with the keyboard. On closing,
//   the game hears the notifications a console sends. From "New Profile" the window only asks for
//   a name, since the menu lists the profiles itself, and signs the new profile in.
//
// The overlay does not take exclusive input: the SDK reads every pad as neutral while a dialog
// holds it, which would hide the controllers from the overlay too.
//
// The controllers are read on a thread of this file's own, never while the overlay draws. Reading
// them on the UI thread deadlocks once the game reads the same controller: the game's read holds
// the input system and waits for the UI thread, while the UI thread waits for the input system.
// The poll thread and the overlay share the state under a mutex, and neither calls the input
// system while holding it.

#include "controller_setup.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <format>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include <imgui.h>

#include <rex/hid/input_system.h>
#include <rex/hid/pad.h>
#include <rex/kernel/object/notification_broadcaster.h>
#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
#include <rex/path_settings.h>
#include <rex/ui/ui_system.h>

#include "controller_types.h"
#include "game_dialog.h"
#include "instrument_detect.h"
#include "profile_menu.h"
#include "profiles.h"

namespace rb3dx {
namespace {

using rex::hid::IInputSystem;

// System notifications, as a console sends them around its own sign-in screen.
constexpr rex::kernel::XNotificationID kXnSysUi = 0x00000009;             // data: 1 shown, 0 hidden
constexpr rex::kernel::XNotificationID kXnSysSigninChanged = 0x0000000A;  // data: signed in mask

std::atomic<rex::kernel::INotificationBroadcaster*> g_broadcaster{nullptr};
std::atomic<bool> g_sign_in_requested{false};
std::atomic<bool> g_input_paused{false};
std::atomic<int> g_last_pressed_pad{-1};  // The game pad that last pressed a button, -1 for none.
std::atomic<u32> g_drop_out_pads{0};      // Bit per game pad that dropped out, for the poll thread.

void Broadcast(rex::kernel::XNotificationID id, u32 data) {
  if (auto* broadcaster = g_broadcaster.load()) {
    broadcaster->BroadcastNotification(id, data);
  }
}

class ControllerSetup {
 public:
  ControllerSetup(IInputSystem& input, std::filesystem::path profiles_file)
      : input_(input), profiles_(std::move(profiles_file)) {
    profiles_.Load();
    // A button held when the setup starts, such as the one that started the program, does not
    // count as a press.
    for (u32 user = 0; user < kMaxUsers; ++user) {
      const auto reading = input_.GetState(user);
      slots_[user].held = reading ? reading->state.buttons : 0;
    }
    thread_ = std::jthread([this](std::stop_token stop) { Run(stop); });
  }

  // See the functions of the same name in controller_setup.h.
  std::vector<Profile> FreeProfiles(u32 pad) {
    std::lock_guard lock(mutex_);
    std::vector<Profile> free;
    for (const Profile& profile : profiles_.List()) {
      if (!PlayerOf(profile.xuid, pad)) {
        free.push_back(profile);
      }
    }
    return free;
  }

  void SignInProfile(u32 pad, u64 xuid) {
    std::lock_guard lock(mutex_);
    const auto& list = profiles_.List();
    const auto it = std::find_if(list.begin(), list.end(),
                                 [xuid](const Profile& p) { return p.xuid == xuid; });
    if (it == list.end() || PlayerOf(xuid, pad)) {
      return;
    }
    Apply(pad, *it);
    Broadcast(kXnSysSigninChanged, SignInMask());
  }

  // Draws the open windows. UI thread. Never calls the input system.
  void Draw(ImGuiIO& io) {
    std::lock_guard lock(mutex_);
    if (sign_in_ == SignInStage::kOpen && signer_) {
      if (naming_) {
        DrawNewProfile(io, *signer_);
      } else {
        DrawSignIn(io, *signer_);
      }
    }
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

  enum class SignInStage {
    kClosed,
    kOpen,
    kClosing,  // Done. The game reads buttons again once every button is up.
  };

  struct Slot {
    Stage stage = Stage::kWaiting;
    u16 held = 0;                         // Buttons down at the last poll.
    u8 subtype = kSubtypeGamepad;         // From its capabilities, corrected by AskSubtype.
    bool corrected = false;               // The input driver reports another subtype.
    size_t highlighted = 0;               // Index into ControllerTypes().
    size_t picked = 0;
  };

  // What one poll read from the input system, taken without the mutex.
  struct Reading {
    bool present = false;
    u16 buttons = 0;
    u8 subtype = kSubtypeGamepad;
    bool corrected = false;
  };

  // The answer of AskSubtype for the controller on a slot. Poll thread only.
  struct Detection {
    int tries = 0;
    std::optional<u8> subtype;
  };

  void Run(std::stop_token stop) {
    using namespace std::chrono_literals;
    // SDL can list a new controller a moment after the SDK does.
    constexpr int kMaxTries = 60;
    std::array<Detection, kMaxUsers> detections;
    while (!stop.stop_requested()) {
      std::array<Reading, kMaxUsers> readings;
      for (u32 user = 0; user < kMaxUsers; ++user) {
        Reading& r = readings[user];
        r.present = HasController(input_, user);
        Detection& detection = detections[user];
        if (!r.present) {
          detection = {};
          continue;
        }
        const auto state = input_.GetState(user);
        r.buttons = state ? state->state.buttons : 0;
        const auto caps = input_.GetCapabilities(user);
        r.subtype = caps ? caps->subtype : kSubtypeGamepad;
        if (!detection.subtype && detection.tries < kMaxTries) {
          ++detection.tries;
          detection.subtype = AskSubtype(user);
          if (detection.subtype && caps) {
            REXLOG_INFO("controllers: slot {} capabilities: subtype {:#04x}, flags {:#06x}, "
                        "buttons {:#06x}",
                        user + 1, caps->subtype, caps->flags, caps->supported.buttons);
          }
        }
        const u8 answer = detection.subtype.value_or(0);
        if (answer && answer != r.subtype) {
          r.subtype = answer;
          r.corrected = true;
        }
      }
      {
        std::lock_guard lock(mutex_);
        if (const u32 drops = g_drop_out_pads.exchange(0)) {
          for (u32 pad = 0; pad < kMaxUsers; ++pad) {
            if (drops & (1u << pad)) {
              DropOut(pad);
            }
          }
        }
        if (g_sign_in_requested.exchange(false) && sign_in_ != SignInStage::kOpen) {
          BeginSignIn();
        }
        for (u32 user = 0; user < kMaxUsers; ++user) {
          Update(user, readings[user]);
        }
        if (sign_in_ == SignInStage::kClosing) {
          const bool all_up = std::all_of(readings.begin(), readings.end(),
                                          [](const Reading& r) { return r.buttons == 0; });
          if (all_up) {
            sign_in_ = SignInStage::kClosed;
            g_input_paused.store(false);
          }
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
        ReleasePad(user);
      }
      slot.held = 0;
      return;
    }
    slot.subtype = reading.subtype;
    slot.corrected = reading.corrected;
    const u16 pressed = reading.buttons & ~slot.held;
    slot.held = reading.buttons;

    switch (slot.stage) {
      case Stage::kWaiting:
        if (pressed & kPadA) {
          // The controllers become players in the order they press A.
          if (!AssignPad(user)) {
            REXLOG_WARN("controllers: slot {} pressed A, but four players are already in",
                        user + 1);
            break;
          }
          slot.stage = Stage::kPicking;
          slot.highlighted = FirstAllowed(user);
          REXLOG_INFO("controllers: slot {} pressed A, asking what it is", user + 1);
        }
        break;
      case Stage::kPicking:
        if (pressed & kPadB) {
          slot.stage = Stage::kWaiting;
          ReleasePad(user);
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
          // Automatic keeps the driver's capabilities, unless their subtype is wrong.
          SetSlotReady(user, true,
                       slot.picked      ? static_cast<u8>(slot.picked)
                       : slot.corrected ? TypeOfSubtype(slot.subtype)
                                        : u8{0});
        }
        break;
      case Stage::kReady:
        if (sign_in_ != SignInStage::kOpen) {
          // The player who pressed the game's sign-in button is the last one to press a button.
          if (pressed) {
            last_pressed_ = user;
          }
        } else if (signer_ == user) {
          if (pressed & (kPadA | kPadStart)) {
            if (naming_) {
              AddAndSignIn();
            } else {
              FinishSignIn(true);
            }
          } else if (pressed & kPadB) {
            FinishSignIn(false);
          } else if (naming_) {
            break;
          } else if (pressed & (kPadDPadDown | kPadDPadRight)) {
            MoveChoice(+1);
          } else if (pressed & (kPadDPadUp | kPadDPadLeft)) {
            MoveChoice(-1);
          }
        }
        break;
    }
  }

  // The player on a game pad dropped out in the game's menu: sign them out and disconnect their
  // controller. The buttons it holds stay held, so the A that chose "Drop out" does not open the
  // type picker at once. Runs with mutex_ held.
  void DropOut(u32 pad) {
    if (GetSignIn(pad)) {
      SignIns sign_ins;
      for (u32 other = 0; other < kMaxUsers; ++other) {
        sign_ins[other] = other == pad ? std::nullopt : GetSignIn(other);
      }
      SetSignIns(sign_ins);
      Broadcast(kXnSysSigninChanged, SignInMask());
    }
    if (const auto user = PadSlot(pad)) {
      slots_[*user].stage = Stage::kWaiting;
      SetSlotReady(*user, false);
      ReleasePad(*user);
      if (last_pressed_ == user) {
        last_pressed_.reset();
      }
    }
    REXLOG_INFO("controllers: player {} dropped out, signed out and disconnected", pad + 1);
  }

  // --- Sign-in. Every function here runs with mutex_ held. ---
  //
  // The window shows for one player, the one who pressed the sign-in button. Its list is "Not
  // signed in", then the profiles: position 0 is "Not signed in" and position i + 1 is profile i.

  // The player of the controller that pressed the sign-in button: the last set up controller to
  // press a button, or the first player when that one is gone.
  std::optional<u32> FindSigner() const {
    if (last_pressed_ && slots_[*last_pressed_].stage == Stage::kReady &&
        SlotPad(*last_pressed_)) {
      return last_pressed_;
    }
    for (u32 pad = 0; pad < kMaxUsers; ++pad) {
      const auto user = PadSlot(pad);
      if (user && slots_[*user].stage == Stage::kReady) {
        return user;
      }
    }
    return std::nullopt;
  }

  void BeginSignIn() {
    message_.clear();
    new_name_[0] = '\0';
    signer_ = FindSigner();
    const auto pad = signer_ ? SlotPad(*signer_) : std::nullopt;
    naming_ = pad && IsProfileMenuOpen(*pad);
    focus_name_ = naming_;
    if (!pad) {
      // Nobody to sign in. Close at once, so the game is not left waiting.
      REXLOG_WARN("profiles: the game asks to sign in, but no controller is set up");
      sign_in_ = SignInStage::kOpen;
      FinishSignIn(false);
      return;
    }
    sign_in_ = SignInStage::kOpen;
    // Start on the profile signed in on this player now.
    choice_ = 0;
    if (const auto current = GetSignIn(*pad)) {
      const auto& list = profiles_.List();
      for (size_t i = 0; i < list.size(); ++i) {
        if (list[i].xuid == current->xuid) {
          choice_ = i + 1;
        }
      }
    }
    REXLOG_INFO("profiles: player {} is signing in", *pad + 1);
  }

  // Closes the window. With apply, signs the chosen profile in on the player, otherwise nothing
  // changes. The game hears XN_SYS_SIGNINCHANGED either way, as from the console's own screen.
  void FinishSignIn(bool apply) {
    const auto pad = signer_ ? SlotPad(*signer_) : std::nullopt;
    if (apply && pad && Allowed(choice_)) {
      Apply(*pad, choice_ ? std::optional<Profile>(profiles_.List()[choice_ - 1]) : std::nullopt);
    }
    sign_in_ = SignInStage::kClosing;
    signer_.reset();
    Broadcast(kXnSysSigninChanged, SignInMask());
    Broadcast(kXnSysUi, 0);
  }

  // Signs a profile in on a pad, or signs the pad out, without telling the game.
  void Apply(u32 pad, std::optional<Profile> profile) {
    SignIns sign_ins;
    for (u32 other = 0; other < kMaxUsers; ++other) {
      sign_ins[other] = other == pad ? profile : GetSignIn(other);
    }
    SetSignIns(sign_ins);
    if (profile) {
      profiles_.MoveToFront(profile->xuid);
    }
  }

  // The player other than the one on own_pad who has a profile signed in, or nothing.
  static std::optional<u32> PlayerOf(u64 xuid, std::optional<u32> own_pad) {
    for (u32 pad = 0; pad < kMaxUsers; ++pad) {
      const auto profile = GetSignIn(pad);
      if (pad != own_pad && profile && profile->xuid == xuid) {
        return pad;
      }
    }
    return std::nullopt;
  }

  // The player another profile is signed in on, so it cannot be picked here, or nothing.
  std::optional<u32> TakenBy(size_t position) const {
    if (position == 0 || position > profiles_.List().size()) {
      return std::nullopt;
    }
    return PlayerOf(profiles_.List()[position - 1].xuid,
                    signer_ ? SlotPad(*signer_) : std::nullopt);
  }

  bool Allowed(size_t position) const {
    return position <= profiles_.List().size() && !TakenBy(position);
  }

  void MoveChoice(int step) {
    const size_t count = profiles_.List().size() + 1;
    size_t position = choice_;
    for (size_t tries = 0; tries < count; ++tries) {
      position = (position + count + step) % count;
      if (Allowed(position)) {
        choice_ = position;
        return;
      }
    }
  }

  void DrawSignIn(ImGuiIO& io, u32 user) {
    using Tone = GameDialog::Tone;
    const u32 pad = SlotPad(user).value_or(user);
    const auto& list = profiles_.List();

    // A long list shows the part around the highlighted choice.
    constexpr size_t kMaxRows = 8;
    const size_t count = list.size() + 1;
    const size_t rows = std::min(count, kMaxRows);
    const size_t first = std::min(choice_ - std::min(choice_, rows / 2), count - rows);

    constexpr float kSmall = 18.0f;
    const float content = 22.0f + 4.0f + 27.0f + 16.0f + rows * GameDialog::kChoiceHeight + 14.0f +
                          GameDialog::kInputHeight + 6.0f + kSmall;
    const float height = std::max(403.0f, content + 56.0f);
    GameDialog dialog(io, "###rb3dx_sign_in", height);
    dialog.Space((height - content) * 0.5f);
    dialog.Text(std::format("Player {}", pad + 1), 22.0f, Tone::kDim);
    dialog.Space(4.0f);
    dialog.Text("Which profile is this?", 27.0f);
    dialog.Space(16.0f);
    for (size_t position = first; position < first + rows; ++position) {
      const std::string name = position ? list[position - 1].name : Capitals("Not signed in");
      const auto taken = TakenBy(position);
      const std::string note = taken ? std::format("player {}", *taken + 1) : std::string();
      if (dialog.Choice(name, choice_ == position, !taken, note)) {
        choice_ = position;
        FinishSignIn(true);
        return;
      }
    }
    dialog.Space(14.0f);
    if (dialog.Input("New profile name", new_name_, sizeof(new_name_), "ADD")) {
      AddProfile();
    }
    dialog.Space(6.0f);
    dialog.Text(message_.empty() ? " " : message_, kSmall, Tone::kWarning);
  }

  // The window for "New Profile".
  void DrawNewProfile(ImGuiIO& io, u32 user) {
    using Tone = GameDialog::Tone;
    constexpr float kHeight = 300.0f;
    constexpr float kSmall = 18.0f;
    constexpr float kContent =
        22.0f + 4.0f + 27.0f + 22.0f + GameDialog::kInputHeight + 10.0f + kSmall;
    GameDialog dialog(io, "###rb3dx_new_profile", kHeight);
    dialog.Space((kHeight - kContent) * 0.5f);
    dialog.Text(std::format("Player {}", SlotPad(user).value_or(user) + 1), 22.0f, Tone::kDim);
    dialog.Space(4.0f);
    dialog.Text("Name your new profile", 27.0f);
    dialog.Space(22.0f);
    const bool add =
        dialog.Input("Profile name", new_name_, sizeof(new_name_), "ADD", focus_name_);
    focus_name_ = false;
    dialog.Space(10.0f);
    dialog.Text(message_.empty() ? " " : message_, kSmall, Tone::kWarning);
    if (add) {
      AddAndSignIn();
    }
  }

  // Adds the profile typed into the window for "New Profile" and signs it in. With a name that is
  // not valid, the window stays open and says why.
  void AddAndSignIn() {
    if (AddProfile()) {
      FinishSignIn(true);
    }
  }

  // Adds the profile typed into the sign-in window and highlights it. Returns false, with a message
  // for the player, when the name is not valid.
  bool AddProfile() {
    message_ = profiles_.CheckName(new_name_);
    if (!message_.empty()) {
      return false;
    }
    if (const auto index = profiles_.Create(new_name_)) {
      choice_ = *index + 1;
    }
    new_name_[0] = '\0';
    return true;
  }

  // --- The type picker. Every function here runs with mutex_ held. ---

  // The subtype the game would see on a slot with a type: the type's, or for Automatic the one in
  // its capabilities.
  u8 SubtypeFor(u32 user, size_t type_index) const {
    const auto types = ControllerTypes();
    if (type_index && type_index < types.size()) {
      return types[type_index].subtype;
    }
    return slots_[user].subtype;
  }

  // Why a type cannot be picked on a slot, or empty when it can. The game takes one gamepad and
  // one drum kit at most, so another controller already set up as one of those blocks it.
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
        return std::format("player {} is already {}", SlotPad(other).value_or(other) + 1,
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
      return std::format("Automatic ({})", SubtypeName(SubtypeFor(user, 0)));
    }
    return ControllerTypes()[type_index].name;
  }

  void DrawPicker(ImGuiIO& io, u32 user) {
    Slot& slot = slots_[user];
    const std::string id = std::format("###controller_setup_{}", user);
    const size_t count = ControllerTypes().size();
    const float content = 22.0f + 4.0f + 27.0f + 20.0f + count * GameDialog::kChoiceHeight;
    const float height = std::max(403.0f, content + 56.0f);
    GameDialog dialog(io, id.c_str(), height);
    dialog.Space((height - content) * 0.5f);
    dialog.Text(std::format("Player {}", SlotPad(user).value_or(user) + 1), 22.0f,
                GameDialog::Tone::kDim);
    dialog.Space(4.0f);
    dialog.Text("What kind of controller is this?", 27.0f);
    dialog.Space(20.0f);
    for (size_t i = 0; i < count; ++i) {
      const std::string blocked = Blocked(user, i);
      if (dialog.Choice(Capitals(Label(user, i)), slot.highlighted == i, blocked.empty(),
                        blocked) &&
          slot.stage == Stage::kPicking) {
        slot.highlighted = i;
        Pick(user, i);
      }
    }
  }

  IInputSystem& input_;
  std::mutex mutex_;
  ProfileStore profiles_;
  std::array<Slot, kMaxUsers> slots_{};
  SignInStage sign_in_ = SignInStage::kClosed;
  std::optional<u32> last_pressed_;  // The set up controller slot that last pressed a button.
  std::optional<u32> signer_;        // The controller slot signing in while the window is open.
  size_t choice_ = 0;                // The highlighted position in the sign-in list.
  char new_name_[kMaxNameLength + 1] = {};
  bool naming_ = false;      // The window only asks for the name of a new profile.
  bool focus_name_ = false;  // Put the keyboard in the name box on the next frame.
  std::string message_;
  std::jthread thread_;  // Last, so it stops before the state it uses goes away.
};

// The setup the game's threads reach through the functions below, null when there is none.
std::mutex g_setup_mutex;
ControllerSetup* g_setup = nullptr;

// The dialog the UI system draws. It owns the setup, so the poll thread stops with it.
class ControllerSetupOverlay final : public rex::ui::DialogBase {
 public:
  ControllerSetupOverlay(IInputSystem& input, std::filesystem::path profiles_file)
      : setup_(input, std::move(profiles_file)) {
    std::lock_guard lock(g_setup_mutex);
    g_setup = &setup_;
  }
  ~ControllerSetupOverlay() override {
    std::lock_guard lock(g_setup_mutex);
    g_setup = nullptr;
  }

  bool Draw(ImGuiIO& io) override {
    setup_.Draw(io);
    return true;  // Stays for the whole session.
  }

 private:
  ControllerSetup setup_;
};

}  // namespace

void StartControllerSetup(rex::kernel::TitleRuntime& title) {
  g_broadcaster.store(&title.GetNotificationBroadcaster());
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
  std::filesystem::path profiles_file = REX_PATHS().user_root.Get() / "profiles.txt";
  ui->PostTask([ui, input, profiles_file] {
    LoadGameDialogFont(ui->GetFonts());
    ui->AddDialog(std::make_unique<ControllerSetupOverlay>(*input, profiles_file));
  });
  REXLOG_INFO("controllers: press A on a controller to set it up");
}

void OpenSignIn(u32 panes, u32 flags) {
  REXLOG_INFO("profiles: the game asks to sign in (panes {}, flags {:#x})", panes, flags);
  if (g_input_paused.exchange(true)) {
    return;  // Already open.
  }
  Broadcast(kXnSysUi, 1);
  g_sign_in_requested.store(true);
}

std::vector<Profile> FreeProfiles(u32 pad) {
  std::lock_guard lock(g_setup_mutex);
  return g_setup ? g_setup->FreeProfiles(pad) : std::vector<Profile>();
}

void SignInProfile(u32 pad, u64 xuid) {
  std::lock_guard lock(g_setup_mutex);
  if (g_setup) {
    g_setup->SignInProfile(pad, xuid);
  }
}

bool IsGameInputPaused() { return g_input_paused.load(); }

void NotePadPress(u32 pad) {
  if (pad < kMaxUsers) {
    g_last_pressed_pad.store(static_cast<int>(pad));
  }
}

void DropOutLastPad() {
  const int pad = g_last_pressed_pad.exchange(-1);
  if (pad < 0) {
    REXLOG_WARN("controllers: a player dropped out, but no pad pressed a button");
    return;
  }
  g_drop_out_pads.fetch_or(1u << pad);
}

}  // namespace rb3dx
