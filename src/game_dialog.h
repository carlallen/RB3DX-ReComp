// rb3dx - ReXGlue Recompiled Project
//
// An overlay window that looks like the game's own dialogs, such as the one Exit Game opens: a
// blue panel with sunburst rays and a steel frame, white text, and a yellow bar behind the
// highlighted choice. Everything is drawn here, with a font from the system, so it needs no game
// files.

#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include <imgui.h>

namespace rb3dx {

/** Loads the font. Call once on the UI thread, before the first GameDialog. */
void LoadGameDialogFont(ImFontAtlas& fonts);

/** The text in capitals, as the game writes its choices. */
std::string Capitals(std::string_view text);

/**
 * Draws one dialog in the middle of the screen, from top to bottom, while it exists. Sizes are in
 * units of a 1280x720 picture, as the game scales its own. UI thread, inside a frame.
 */
class GameDialog {
 public:
  /**
   * @param id The window's ImGui ID, which tells open dialogs apart.
   * @param height The panel's height.
   */
  GameDialog(const ImGuiIO& io, const char* id, float height);
  ~GameDialog();
  GameDialog(const GameDialog&) = delete;
  GameDialog& operator=(const GameDialog&) = delete;

  /** Leaves empty space. */
  void Space(float height) { y_ += height * scale_; }

  enum class Tone { kNormal, kDim, kWarning };

  /** A centered line of text. Text that is too wide gets smaller. */
  void Text(std::string_view text, float size, Tone tone = Tone::kNormal);

  /** The height of one choice. */
  static constexpr float kChoiceHeight = 35.0f;
  /** The height of the text box. */
  static constexpr float kInputHeight = 36.0f;

  /**
   * A choice.
   *
   * @param note Shown small after the label, such as why the choice is not available.
   * @return Whether the mouse clicked it. Never for a choice that is not enabled.
   */
  bool Choice(std::string_view label, bool highlighted, bool enabled = true,
              std::string_view note = {});

  /**
   * A text box with a button after it.
   *
   * @param hint Shown while the box is empty.
   * @param focus Puts the keyboard in the box. Pass it on the first frame only.
   * @return Whether the button was clicked or Enter was pressed.
   */
  bool Input(const char* hint, char* text, size_t size, const char* button,
             bool focus = false);

 private:
  void DrawPanel();

  ImDrawList* draw_ = nullptr;
  float scale_ = 1.0f;
  ImVec2 min_;
  ImVec2 max_;
  float y_ = 0.0f;
  int choices_ = 0;
};

}  // namespace rb3dx
