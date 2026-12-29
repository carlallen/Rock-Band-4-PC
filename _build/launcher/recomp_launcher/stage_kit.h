// Settings > Stage Kit (Rock Band 4): what is typed there, checked as the game reads it
// (src/rb4native/host/stage_kit_show.h, ParseLeds and ParseColors; patches/0245-stage-kit.patch).

#pragma once

#include <array>
#include <string>
#include <string_view>

namespace launcher::stage_kit {

inline constexpr int kChannels = 33;  // eight LEDs of four colours, and the strobe
inline constexpr int kColors = 5;     // red, green, blue, yellow, the strobe

inline std::string WithoutSpaces(std::string_view text) {
  std::string out;
  for (char c : text) {
    if (c != ' ') out += c;
  }
  return out;
}

// "1,2,3+40,8-11,-": LEDs of 1 (the strip's first) to 256, their ranges, several joined with +, or - for none; at most kChannels of these.
// Nothing at all is the default.
inline bool ValidLeds(std::string_view typed) {
  const std::string text = WithoutSpaces(typed);
  if (text.empty()) return true;
  size_t at = 0;
  auto number = [&] {
    int n = -1;
    while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
      n = (n < 0 ? 0 : n) * 10 + (text[at++] - '0');
      if (n > 256) return -1;
    }
    return n;
  };
  for (int channel = 0; channel < kChannels; ++channel) {
    if (at < text.size() && text[at] == '-') {
      ++at;
    } else {
      for (;;) {
        const int first = number();
        int last = first;
        if (at < text.size() && text[at] == '-') ++at, last = number();
        if (first < 1 || last < first) return false;
        if (at == text.size() || text[at] != '+') break;
        ++at;
      }
    }
    if (at == text.size()) return true;
    if (text[at++] != ',') return false;
  }
  return false;
}

// "FF0000,00FF00,0000FF,FFFF00,FFFFFF", with a # or not. Nothing at all is the default.
inline bool ValidColors(std::string_view typed) {
  int digits = 0, colors = 0;
  for (char c : typed) {
    if (c == ' ' || c == '#') continue;
    if (c == ',') {
      if (digits != 6) return false;
      digits = 0, ++colors;
    } else if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) {
      ++digits;
    } else {
      return false;
    }
  }
  return (digits == 0 && colors == 0) || (digits == 6 && colors == kColors - 1);
}

// Addresses or names of devices, separated by commas or spaces.
inline bool ValidAddresses(std::string_view typed) {
  for (char c : typed) {
    const bool name = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '-' || c == '_';
    if (!name && c != ' ' && c != ',' && c != ';') return false;
  }
  return true;
}

// One address or name.
inline bool ValidAddress(std::string_view typed) {
  const size_t first = typed.find_first_not_of(' ');
  if (first == std::string_view::npos) return true;
  typed = typed.substr(first, typed.find_last_not_of(' ') + 1 - first);
  return ValidAddresses(typed) && typed.find_first_of(" ,;") == std::string_view::npos;
}

// --- Colors and LEDs (page_wled.cpp): the two texts above as a field for each colour and each light ---

inline constexpr std::array<const char*, kColors> kDefaultColors{"FF0000", "00FF00", "0000FF", "FFFF00", "FFFFFF"};

// A light's LEDs as typed ("1, 2, 8-11", or nothing for none) as they are saved ("1+2+8-11", "-").
inline std::string SavedLeds(std::string_view typed) {
  std::string out;
  bool part = false;
  for (char c : typed) {
    if (c == ' ') continue;
    if (c == ',' || c == '+') {
      part = false;
      continue;
    }
    if (!part && !out.empty()) out += '+';
    part = true;
    out += c;
  }
  return out.empty() ? "-" : out;
}

inline std::array<std::string, kChannels> LedFields(std::string_view saved) {
  std::array<std::string, kChannels> out;
  const std::string text = WithoutSpaces(saved);
  if (text.empty() || !ValidLeds(text)) {
    for (int i = 0; i < kChannels; ++i) out[size_t(i)] = std::to_string(i + 1);
    return out;
  }
  size_t channel = 0;
  for (char c : text) {
    if (c == ',') {
      ++channel;
    } else {
      out[channel] += c == '+' ? ',' : c;
    }
  }
  for (std::string& field : out) {
    if (field == "-") field.clear();
  }
  return out;
}

// "" for each light on the LED of its number.
inline std::string SavedLedFields(const std::array<std::string, kChannels>& fields) {
  std::string out;
  bool usual = true;
  for (int i = 0; i < kChannels; ++i) {
    const std::string leds = SavedLeds(fields[size_t(i)]);
    usual &= leds == std::to_string(i + 1);
    out += (i ? "," : "") + leds;
  }
  return usual ? std::string() : out;
}

// "FF8000" or "#ff8000" as its six digits in capitals; nothing when it is something else.
inline std::string ColorDigits(std::string_view typed) {
  std::string out;
  for (char c : typed) {
    if (c == ' ' || (c == '#' && out.empty())) continue;
    if (c >= 'a' && c <= 'f') c = char(c - 'a' + 'A');
    if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'))) return {};
    out += c;
  }
  return out.size() == 6 ? out : std::string();
}

inline std::array<std::string, kColors> ColorFields(std::string_view saved) {
  std::array<std::string, kColors> out;
  const std::string text = WithoutSpaces(saved);
  if (text.empty() || !ValidColors(text)) {
    for (size_t i = 0; i < out.size(); ++i) out[i] = kDefaultColors[i];
    return out;
  }
  size_t color = 0;
  for (char c : text) {
    if (c == ',') {
      ++color;
    } else {
      out[color] += c;
    }
  }
  for (std::string& field : out) field = ColorDigits(field);
  return out;
}

// "" for the usual ones.
inline std::string SavedColorFields(const std::array<std::string, kColors>& fields) {
  std::string out;
  bool usual = true;
  for (size_t i = 0; i < fields.size(); ++i) {
    const std::string digits = ColorDigits(fields[i]);
    usual &= digits == kDefaultColors[i];
    out += (i ? "," : "") + digits;
  }
  return usual ? std::string() : out;
}

}  // namespace launcher::stage_kit
