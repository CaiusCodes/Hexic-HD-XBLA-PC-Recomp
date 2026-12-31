#pragma once
// Controller button icons for the pad in use: Kenney's Input Prompts (CC0,
// www.kenney.nl), icon fonts built into the exe (res/prompts, src/hexic_hd.rc).
//  - Over the game's own prompts (HexicKeycapOverlay) for a PlayStation,
//    Nintendo or Steam Deck pad. An Xbox pad, or one of unknown make, keeps the
//    game's own icons, which are right for it.
//  - In the PC dialogs' hint lines, for every pad.
// Buttons go by place, as SDL reports them: the bottom one is the game's A,
// labelled B on a Nintendo pad. The families, icons and colours follow the
// MechAssault and Breakdown ports.

#include <windows.h>

#include <algorithm>
#include <iterator>
#include <string>

#include <imgui.h>

#include <rex/input/input_driver.h>

#include "hexic_input_mode.h"

namespace hexic_pad_icons {

enum Icon : int { kA, kB, kX, kY, kStart, kLB, kRB, kIconCount };

struct Set {
  const wchar_t* resource;    // RCDATA name in hexic_hd.rc
  ImWchar codes[kIconCount];  // from the pack's *_map.txt files
  ImWchar solid[4];           // PlayStation: the filled twins of the outlined face buttons
  ImU32 ink[4];               // face buttons
};

constexpr ImU32 kWhite = IM_COL32(250, 250, 250, 255);
constexpr ImU32 kBacking = IM_COL32(22, 22, 26, 255);

inline constexpr Set kSets[] = {
    {L"PROMPTS_XBOX",
     {0xE004, 0xE006, 0xE01E, 0xE020, 0xE014, 0xE043, 0xE049},
     {},
     {IM_COL32(0x7D, 0xB7, 0x00, 255), IM_COL32(0xEF, 0x4E, 0x29, 255), IM_COL32(0x00, 0x9F, 0xEB, 255),
      IM_COL32(0xFE, 0xB5, 0x04, 255)}},
    {L"PROMPTS_PLAYSTATION",
     {0xE04C, 0xE042, 0xE052, 0xE054, 0xE024, 0xE078, 0xE080},
     {0xE04B, 0xE041, 0xE051, 0xE053},
     {IM_COL32(0x7C, 0x66, 0xE8, 255), IM_COL32(0xFF, 0x66, 0x66, 255), IM_COL32(0xFF, 0x69, 0xF8, 255),
      IM_COL32(0x40, 0xE2, 0xA0, 255)}},
    {L"PROMPTS_SWITCH",
     {0xE006, 0xE004, 0xE01A, 0xE018, 0xE00E, 0xE00A, 0xE010},
     {},
     {kWhite, kWhite, kWhite, kWhite}},
    {L"PROMPTS_DECK",
     {0xE001, 0xE003, 0xE01D, 0xE01F, 0xE00F, 0xE007, 0xE013},
     {},
     {kWhite, kWhite, kWhite, kWhite}},
};
constexpr int kSetCount = int(std::size(kSets));
constexpr float kLoadedSize = 64.0f;

inline ImFont* g_fonts[kSetCount] = {};

// Whether the game's own (Xbox) icons are wrong for the pad in use.
inline bool NeedsOwnIcons() {
  using rex::input::ControllerFamily;
  const ControllerFamily family = hexic_input_mode::Family();
  return family == ControllerFamily::kPlayStation || family == ControllerFamily::kNintendo ||
         family == ControllerFamily::kSteamDeck;
}

inline int CurrentSet() {
  using rex::input::ControllerFamily;
  switch (hexic_input_mode::Family()) {
    case ControllerFamily::kPlayStation: return 1;
    case ControllerFamily::kNintendo: return 2;
    case ControllerFamily::kSteamDeck: return 3;
    default: return 0;
  }
}

// Before the font atlas is built (OnConfigureFonts): only the icons used here.
inline void LoadFonts(ImFontAtlas* atlas) {
  static ImWchar ranges[kSetCount][(kIconCount + 4) * 2 + 1];
  for (int s = 0; s < kSetCount; ++s) {
    HRSRC found = FindResourceW(nullptr, kSets[s].resource, MAKEINTRESOURCEW(10) /* RT_RCDATA */);
    HGLOBAL loaded = found ? LoadResource(nullptr, found) : nullptr;
    void* data = loaded ? LockResource(loaded) : nullptr;
    if (!data) continue;
    ImWchar* out = ranges[s];
    for (ImWchar code : kSets[s].codes) *out++ = code, *out++ = code;
    for (ImWchar code : kSets[s].solid) {
      if (code) *out++ = code, *out++ = code;
    }
    *out = 0;
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;
    g_fonts[s] = atlas->AddFontFromMemoryTTF(data, int(SizeofResource(nullptr, found)), kLoadedSize, &config,
                                             ranges[s]);
  }
}

// One glyph, its ink centred on `centre`; `height` is the em square's.
inline void DrawGlyph(ImDrawList* dl, ImFont* font, ImWchar code, ImVec2 centre, float height, ImU32 color) {
  ImFontBaked* baked = font->GetFontBaked(kLoadedSize);
  const ImFontGlyph* glyph = baked ? baked->FindGlyphNoFallback(code) : nullptr;
  if (!glyph) return;
  const float scale = height / baked->Size;
  font->RenderChar(dl, height,
                   ImVec2(centre.x - (glyph->X0 + glyph->X1) * 0.5f * scale,
                          centre.y - (glyph->Y0 + glyph->Y1) * 0.5f * scale),
                   color, code);
}

// The pad's icon for a button, `size` pixels across; false when it can't be drawn.
inline bool Draw(ImDrawList* dl, Icon icon, ImVec2 centre, float size) {
  const int s = CurrentSet();
  ImFont* font = g_fonts[s];
  if (!font) return false;
  const Set& set = kSets[s];
  const float height = size / 0.76f;  // the icons fill about 3/4 of their square
  const bool face = icon <= kY;
  if (face && set.solid[icon]) DrawGlyph(dl, font, set.solid[icon], centre, height, kBacking);
  DrawGlyph(dl, font, set.codes[icon], centre, height, face ? set.ink[icon] : kWhite);
  return true;
}

// Hint lines with icons in them: "{A}  Open      {B}  Back". Icons are a little
// taller than the text. draw == false only measures. Returns the width.
inline float Line(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, ImU32 color, const char* text, bool draw) {
  static constexpr const char* kNames[kIconCount] = {"{A}", "{B}", "{X}", "{Y}", "{START}", "{LB}", "{RB}"};
  const float icon_size = size * 1.25f;
  float x = pos.x;
  const std::string line = text;
  size_t at = 0;
  while (at < line.size()) {
    const size_t open = line.find('{', at);
    const std::string words = line.substr(at, open == std::string::npos ? std::string::npos : open - at);
    if (!words.empty()) {
      if (draw) dl->AddText(font, size, ImVec2(x, pos.y), color, words.c_str());
      x += font->CalcTextSizeA(size, FLT_MAX, 0, words.c_str()).x;
    }
    if (open == std::string::npos) break;
    const size_t close = line.find('}', open);
    if (close == std::string::npos) break;
    const std::string name = line.substr(open, close - open + 1);
    for (int i = 0; i < kIconCount; ++i) {
      if (name != kNames[i]) continue;
      if (draw) Draw(dl, Icon(i), ImVec2(x + icon_size * 0.5f, pos.y + size * 0.5f), icon_size);
      x += icon_size;
    }
    at = close + 1;
  }
  return x - pos.x;
}

}  // namespace hexic_pad_icons
