// Settings > Stage Kit > Colors and LEDs (Rock Band 4): the colour of the WLED strip for each of the Stage Kit's colours
// and its strobe, and the strip's LEDs that show each of its lights: R1, G1, B1, Y1 to Y8, and the strobe. Saved as the
// game reads them (stage_kit.h).

#include <algorithm>
#include <cstdio>
#include <string>

#include "app.h"
#include "stage_kit.h"
#include "ui/board.h"

namespace launcher {

using namespace ui;

namespace {

constexpr std::array<const char*, stage_kit::kColors> kNames{"Red", "Green", "Blue", "Yellow", "Strobe"};

ImU32 ColorOf(const std::string& digits, ImU32 otherwise) {
  const std::string six = stage_kit::ColorDigits(digits);
  return six.empty() ? otherwise : Hex(uint32_t(std::stoul(six, nullptr, 16)));
}

}  // namespace

void App::OpenWledLights() {
  wled_color_fields_ = stage_kit::ColorFields(settings_.o.wled_colors);
  wled_led_fields_ = stage_kit::LedFields(settings_.o.wled_leds);
  Navigate(Page::kStageKit, true);  // the focus on its first control
  wled_lights_open_ = true;
}

void App::WledLightsBoard(const ImRect& area) {
  constexpr Type kTitle{Font::kTitle, 44, -0.02f};
  constexpr Type kIntro{Font::kUiRegular, 20};
  constexpr Type kHeading{Font::kUiBold, 18};
  constexpr Type kLabel{Font::kUiSemiBold, 17};
  constexpr Type kNote{Font::kUiRegular, 16};
  constexpr Type kError{Font::kUiBold, 16};
  constexpr int kPositions = 8, kLit = stage_kit::kColors - 1, kStrobe = stage_kit::kChannels - 1;

  wled_typing_ = ImGui::IsAnyItemActive();
  float y = area.Min.y;
  DrawLabel(kTitle, ImVec2(area.Min.x, y), col::kText, "Colors and LEDs", Px(44.0f * 1.1f));
  y += Px(44.0f * 1.1f + 8.0f);
  y += DrawParagraph(kIntro, ImVec2(area.Min.x, y), area.GetWidth(), 1.4f, ink::kWarmQuiet,
                     "How your WLED strip shows the Stage Kit: eight lights each of red, green, blue and yellow, and a strobe.") +
       Px(24.0f);
  const float top = y;
  std::string error;

  // The colours, at the left: a swatch (it opens a picker) and its digits.
  const float colors_width = Px(400.0f);
  constexpr float kStep = 57.0f, kField = 48.0f;
  DrawLabel(kHeading, ImVec2(area.Min.x, y), col::kText, "Colors");
  y += LineHeight(kHeading) + Px(12.0f);
  ImGui::PushID("##wled_colors");
  for (int i = 0; i < stage_kit::kColors; ++i) {
    std::string& field = wled_color_fields_[size_t(i)];
    const bool valid = !stage_kit::ColorDigits(field).empty();
    if (!valid && error.empty()) error = std::string(kNames[size_t(i)]) + ": a color is six digits of 0 to 9 and A to F, such as FF8000.";
    const float cy = y + Px(kField * 0.5f);
    ImGui::PushID(i);
    LabelMid(kLabel, area.Min.x, cy, valid ? col::kText : ink::kRed, kNames[size_t(i)]);
    const ImRect swatch(ImVec2(area.Min.x + Px(100.0f), y), ImVec2(area.Min.x + Px(180.0f), y + Px(kField)));
    const ItemState state = Item("##swatch", swatch);
    FillRect(swatch, ColorOf(field, Hex(0x000000)), 12.0f);
    StrokeRect(swatch, Hex(0xFFFFFF, state.hovered ? 160 : 60), 12.0f, 2.0f);
    if (state.focused) FocusHalo(swatch, 12.0f, 3.0f, 3.0f);
    if (state.pressed) ImGui::OpenPopup("##picker");
    ImGui::SetNextWindowPos(ImVec2(swatch.Min.x, swatch.Max.y + Px(8.0f)), ImGuiCond_Appearing);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImGui::ColorConvertU32ToFloat4(col::kCardRaised));
    if (ImGui::BeginPopup("##picker")) {
      const ImVec4 now = ImGui::ColorConvertU32ToFloat4(ColorOf(field, Hex(0x000000)));
      float rgb[3] = {now.x, now.y, now.z};
      ImGui::SetNextItemWidth(Px(320.0f));
      if (ImGui::ColorPicker3("##color", rgb, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_NoSidePreview)) {
        auto byte = [](float v) { return int(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
        char digits[8];
        std::snprintf(digits, sizeof(digits), "%02X%02X%02X", byte(rgb[0]), byte(rgb[1]), byte(rgb[2]));
        field = digits;
      }
      ImGui::EndPopup();
    }
    ImGui::PopStyleColor();
    BoardField("##digits", ImRect(ImVec2(swatch.Max.x + Px(14.0f), y), ImVec2(area.Min.x + colors_width, y + Px(kField))), &field, 7,
               stage_kit::kDefaultColors[size_t(i)]);
    ImGui::PopID();
    y += Px(kStep);
  }
  ImGui::PopID();
  DrawParagraph(kNote, ImVec2(area.Min.x, y + Px(8.0f)), colors_width, 1.4f, ink::kWarmNote, "Darker colors make the lights dimmer.");

  // The LEDs, at the right: a row for each place around the kit, a column for each colour, the strobe under them.
  const float left = area.Min.x + colors_width + Px(70.0f);
  y = top;
  DrawLabel(kHeading, ImVec2(left, y), col::kText, "LEDs");
  LabelMid(kNote, left + MeasureText(kHeading, "LEDs").x + Px(16.0f), y + LineHeight(kHeading) * 0.5f, ink::kWarmNote,
           Ellipsize(kNote, "1 is the first. Several: 1,2,3 or 8-11. Empty: none.", area.Max.x - left - Px(90.0f)));
  y += LineHeight(kHeading) + Px(12.0f);
  const float label_width = Px(44.0f), gap = Px(24.0f);
  const float cell = (area.Max.x - left - gap * float(kLit - 1)) / float(kLit);
  auto led_field = [&](int channel, float x, float width, float name_width, const std::string& name) {
    std::string& field = wled_led_fields_[size_t(channel)];
    const bool valid = stage_kit::ValidLeds(stage_kit::SavedLeds(field));
    if (!valid && error.empty()) error = name + ": LEDs are numbers from 1 to 256, such as 5, 1,2,3 or 8-11.";
    LabelMid(kLabel, x, y + Px(kField * 0.5f), valid ? col::kText : ink::kRed, name);
    ImGui::PushID(channel);
    BoardField("##leds", ImRect(ImVec2(x + name_width, y), ImVec2(x + width, y + Px(kField))), &field, 100, "None");
    ImGui::PopID();
  };
  for (int position = 0; position < kPositions; ++position) {
    for (int color = 0; color < kLit; ++color) {
      led_field(position * kLit + color, left + float(color) * (cell + gap), cell, label_width,
                std::string(1, kNames[size_t(color)][0]) + std::to_string(position + 1));
    }
    y += Px(kStep);
  }
  led_field(kStrobe, left, cell * 2.0f + gap, Px(80.0f), kNames[kLit]);

  // The foot: Save, Cancel, the defaults, or what is wrong.
  const float foot = area.Max.y - Px(56.0f);
  PillSpec save = MainPill(PadButton::kA, 56.0f, 18.0f);
  save.has_key = false;  // A (Enter) is the chosen field's
  save.icon = Icon::kCheck;
  float x = area.Min.x;
  if (PillButton("##wled_save", ImVec2(x, foot), save, t_.save, error.empty()).pressed) {
    settings_.o.wled_colors = stage_kit::SavedColorFields(wled_color_fields_);
    settings_.o.wled_leds = stage_kit::SavedLedFields(wled_led_fields_);
    Changed();
    Navigate(Page::kStageKit, PressedByNav());
    return;
  }
  x += PillWidth(save, t_.save) + Px(14.0f);
  const PillSpec cancel = SoftPill(PadButton::kB);
  if (PillButton("##wled_cancel", ImVec2(x, foot + Px(2.0f)), cancel, t_.cancel).pressed) {
    Navigate(Page::kStageKit, PressedByNav());
    return;
  }
  x += PillWidth(cancel, t_.cancel) + Px(14.0f);
  PillSpec usual = cancel;
  usual.has_key = false;
  usual.icon = Icon::kReset;
  usual.pad = 20.0f;
  if (PillButton("##wled_reset", ImVec2(x, foot + Px(2.0f)), usual, t_.hint_reset).pressed) {
    wled_color_fields_ = stage_kit::ColorFields("");
    wled_led_fields_ = stage_kit::LedFields("");
  }
  x += PillWidth(usual, t_.hint_reset) + Px(24.0f);
  if (!error.empty()) LabelMid(kError, x, foot + Px(28.0f), ink::kRed, Ellipsize(kError, error, area.Max.x - x));
}

}  // namespace launcher
