// rb3dx - ReXGlue Recompiled Project

#include "game_dialog.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <numbers>
#include <string>
#include <system_error>

#include <rex/logging/log_category.h>

namespace rb3dx {
namespace {

// Measured on the game's dialog, in units of a 1280x720 picture.
constexpr float kPanelWidth = 724.0f;
constexpr float kTextMargin = 40.0f;
constexpr float kChoiceSize = 30.0f;
constexpr float kNoteSize = 18.0f;
constexpr float kInputSize = 21.0f;
constexpr float kInputWidth = 360.0f;
constexpr float kRayCenter = 0.63f;  // The rays start this far down the panel.
constexpr int kRays = 20;

constexpr ImU32 kPanel = IM_COL32(2, 8, 62, 222);
constexpr ImU32 kRay = IM_COL32(0, 2, 10, 120);
constexpr ImU32 kFrame = IM_COL32(14, 34, 48, 255);
constexpr ImU32 kFrameLight = IM_COL32(40, 78, 96, 255);
constexpr ImU32 kText = IM_COL32(235, 235, 235, 255);
constexpr ImU32 kTextDim = IM_COL32(140, 146, 165, 255);
constexpr ImU32 kTextWarning = IM_COL32(255, 160, 80, 255);
constexpr ImU32 kBox = IM_COL32(0, 2, 14, 220);
constexpr ImU32 kBar = IM_COL32(204, 204, 46, 255);
constexpr ImU32 kBarLight = IM_COL32(228, 229, 92, 255);
constexpr ImU32 kBarText = IM_COL32(38, 38, 6, 255);

ImFont* g_font = nullptr;

ImFont* Font() { return g_font ? g_font : ImGui::GetFont(); }

ImVec2 Measure(std::string_view text, float size) {
  return Font()->CalcTextSizeA(size, 1e6f, 0.0f, text.data(), text.data() + text.size());
}

// The rough metal in each corner of the frame: round lumps along both edges, smaller further out.
void DrawCorner(ImDrawList& draw, ImVec2 corner, float dx, float dy, float scale) {
  constexpr int kLumps = 9;
  for (int pass = 0; pass < 2; ++pass) {
    for (int i = 0; i < kLumps; ++i) {
      const float along = i * 5.0f;
      const float radius = (9.0f - i * 0.75f) * (0.85f + 0.2f * std::sin(i * 2.4f));
      const float off = 1.5f * std::sin(i * 1.7f);
      const float r = (pass ? radius * 0.45f : radius) * scale;
      const ImU32 color = pass ? kFrameLight : kFrame;
      const float shift = pass ? -1.5f : 0.0f;
      draw.AddCircleFilled(ImVec2(corner.x + dx * along * scale,
                                  corner.y + (dy * off + shift) * scale), r, color);
      draw.AddCircleFilled(ImVec2(corner.x + (dx * off + shift) * scale,
                                  corner.y + dy * along * scale), r, color);
    }
  }
}

}  // namespace

std::string Capitals(std::string_view text) {
  std::string caps(text);
  std::transform(caps.begin(), caps.end(), caps.begin(),
                 [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });
  return caps;
}

void LoadGameDialogFont(ImFontAtlas& fonts) {
  if (g_font) {
    return;  // The title restarted, the font is still there.
  }
  // Bold fonts that are close to the game's, the first one that is installed.
  constexpr const char* kFonts[] = {
#ifdef _WIN32
      "C:/Windows/Fonts/arialbd.ttf",
      "C:/Windows/Fonts/segoeuib.ttf",
#else
      "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
      "/usr/share/fonts/liberation-sans-fonts/LiberationSans-Bold.ttf",
      "/usr/share/fonts/liberation-sans/LiberationSans-Bold.ttf",
      "/usr/share/fonts/liberation/LiberationSans-Bold.ttf",
      "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
      "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans-Bold.ttf",
      "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
#endif
  };
  for (const char* path : kFonts) {
    std::error_code error;
    if (std::filesystem::exists(path, error)) {
      g_font = fonts.AddFontFromFileTTF(path, kChoiceSize);
      if (g_font) {
        return;
      }
    }
  }
  REXLOG_WARN("overlay: no bold system font was found, dialogs use the default one");
}

GameDialog::GameDialog(const ImGuiIO& io, const char* id, float height) {
  const ImVec2 screen = io.DisplaySize;
  scale_ = std::min(screen.x / 1280.0f, screen.y / 720.0f);
  const ImVec2 size(kPanelWidth * scale_, height * scale_);
  min_ = ImVec2(std::floor((screen.x - size.x) * 0.5f), std::floor((screen.y - size.y) * 0.5f));
  max_ = ImVec2(min_.x + size.x, min_.y + size.y);
  y_ = min_.y;

  // The window only takes the mouse. NoNav, so the d-pad moves only the caller's highlight.
  ImGui::SetNextWindowPos(min_, ImGuiCond_Always);
  ImGui::SetNextWindowSize(size, ImGuiCond_Always);
  ImGui::Begin(id, nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing);
  draw_ = ImGui::GetWindowDrawList();
  DrawPanel();
}

GameDialog::~GameDialog() { ImGui::End(); }

void GameDialog::DrawPanel() {
  draw_->AddRectFilled(min_, max_, kPanel);

  draw_->PushClipRect(min_, max_, true);
  const ImVec2 center((min_.x + max_.x) * 0.5f, min_.y + (max_.y - min_.y) * kRayCenter);
  const float reach = (max_.x - min_.x) + (max_.y - min_.y);
  constexpr float kStep = std::numbers::pi_v<float> / kRays;
  for (int i = 0; i < kRays; ++i) {
    const float from = 2 * i * kStep;
    const float to = from + kStep;
    draw_->AddTriangleFilled(
        center, ImVec2(center.x + std::cos(from) * reach, center.y + std::sin(from) * reach),
        ImVec2(center.x + std::cos(to) * reach, center.y + std::sin(to) * reach), kRay);
  }
  draw_->PopClipRect();

  // The frame lies on the panel's edge, so half of it is outside the window.
  const float margin = 16.0f * scale_;
  draw_->PushClipRect(ImVec2(min_.x - margin, min_.y - margin),
                      ImVec2(max_.x + margin, max_.y + margin), false);
  draw_->AddRect(min_, max_, kFrame, 0.0f, 0, 5.0f * scale_);
  draw_->AddRect(min_, max_, kFrameLight, 0.0f, 0, 1.5f * scale_);
  DrawCorner(*draw_, min_, 1.0f, 1.0f, scale_);
  DrawCorner(*draw_, ImVec2(max_.x, min_.y), -1.0f, 1.0f, scale_);
  DrawCorner(*draw_, ImVec2(min_.x, max_.y), 1.0f, -1.0f, scale_);
  DrawCorner(*draw_, max_, -1.0f, -1.0f, scale_);
  draw_->PopClipRect();
}

void GameDialog::Text(std::string_view text, float size, Tone tone) {
  float pixels = size * scale_;
  const float room = (max_.x - min_.x) - 2 * kTextMargin * scale_;
  ImVec2 extent = Measure(text, pixels);
  if (extent.x > room) {
    pixels *= room / extent.x;
    extent = Measure(text, pixels);
  }
  const ImVec2 at(std::floor((min_.x + max_.x - extent.x) * 0.5f), std::floor(y_));
  const ImU32 color = tone == Tone::kDim       ? kTextDim
                      : tone == Tone::kWarning ? kTextWarning
                                               : kText;
  draw_->AddText(Font(), pixels, at, color, text.data(),
                 text.data() + text.size());
  y_ += extent.y;
}

bool GameDialog::Choice(std::string_view label, bool highlighted, bool enabled,
                        std::string_view note) {
  const float size = kChoiceSize * scale_;
  const float note_size = kNoteSize * scale_;
  const float pitch = kChoiceHeight * scale_;
  const float gap = 10.0f * scale_;
  const ImVec2 extent = Measure(label, size);
  const ImVec2 note_extent = note.empty() ? ImVec2(0, 0) : Measure(note, note_size);
  const float width = extent.x + (note.empty() ? 0.0f : gap + note_extent.x);
  const float x = std::floor((min_.x + max_.x - width) * 0.5f);
  const float middle = y_ + pitch * 0.5f;

  const float pad = 10.0f * scale_;
  const ImVec2 bar_min(x - pad, y_ + 1.0f * scale_);
  const ImVec2 bar_max(x + width + pad, y_ + pitch - 1.0f * scale_);
  if (highlighted) {
    const float rounding = 4.0f * scale_;
    draw_->AddRectFilled(bar_min, bar_max, kBar, rounding);
    draw_->AddRect(bar_min, bar_max, kBarLight, rounding, 0, 2.0f * scale_);
  }
  const ImU32 color = !enabled ? kTextDim : highlighted ? kBarText : kText;
  draw_->AddText(Font(), size, ImVec2(x, std::floor(middle - extent.y * 0.5f)), color,
                 label.data(), label.data() + label.size());
  if (!note.empty()) {
    draw_->AddText(Font(), note_size,
                   ImVec2(x + extent.x + gap, std::floor(middle - note_extent.y * 0.5f)), color,
                   note.data(), note.data() + note.size());
  }
  y_ += pitch;

  ImGui::PushID(choices_++);
  ImGui::SetCursorScreenPos(bar_min);
  const bool clicked = ImGui::InvisibleButton(
      "choice", ImVec2(bar_max.x - bar_min.x, bar_max.y - bar_min.y));
  ImGui::PopID();
  return clicked && enabled;
}

bool GameDialog::Input(const char* hint, char* text, size_t size, const char* button,
                       bool focus) {
  const ImGuiStyle& style = ImGui::GetStyle();
  // PushFont takes a size from before ImGui's own scaling.
  const float unscaled = style.FontSizeBase / ImGui::GetFontSize();
  const float font_size = kInputSize * scale_;
  const float height = kInputHeight * scale_;
  const float gap = 8.0f * scale_;

  ImGui::PushFont(Font(), font_size * unscaled);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                      ImVec2(10.0f * scale_, (height - font_size) * 0.5f));
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f * scale_);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, std::max(1.0f, 1.5f * scale_));
  ImGui::PushStyleColor(ImGuiCol_Border, kFrameLight);
  ImGui::PushStyleColor(ImGuiCol_FrameBg, kBox);
  ImGui::PushStyleColor(ImGuiCol_Text, kText);
  ImGui::PushStyleColor(ImGuiCol_TextDisabled, kTextDim);
  ImGui::PushStyleColor(ImGuiCol_Button, kFrame);
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kFrameLight);
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, kFrameLight);

  const float button_width = ImGui::CalcTextSize(button).x + 2 * style.FramePadding.x;
  const float width = kInputWidth * scale_ + gap + button_width;
  const float x = std::floor((min_.x + max_.x - width) * 0.5f);
  ImGui::SetCursorScreenPos(ImVec2(x, y_));
  ImGui::SetNextItemWidth(kInputWidth * scale_);
  if (focus) {
    ImGui::SetKeyboardFocusHere();
  }
  const bool enter =
      ImGui::InputTextWithHint("##input", hint, text, size, ImGuiInputTextFlags_EnterReturnsTrue);
  ImGui::SetCursorScreenPos(ImVec2(x + kInputWidth * scale_ + gap, y_));
  const bool clicked = ImGui::Button(button, ImVec2(button_width, height));

  ImGui::PopStyleColor(7);
  ImGui::PopStyleVar(3);
  ImGui::PopFont();
  y_ += height;
  return enter || clicked;
}

}  // namespace rb3dx
