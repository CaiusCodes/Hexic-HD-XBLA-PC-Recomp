#pragma once

// Which input the player is using, for the button prompts (the keycap overlay
// and the Settings hints): the keyboard and mouse, or a controller. The last
// one used wins, so both can be used on the fly; plugging a controller in
// switches to it, and unplugging the last one switches back to the keyboard.
//
// Controller side: InputSystem::SetControllerActivityCallback (SDK), called on
// every pad poll the game makes with what the controller drivers (SDL, which
// covers Xbox, PlayStation and other pads, or XInput) saw for that user.
// Keyboard / mouse side: the game window's own key and mouse events
// (InputModeListener in hexic_hd_app.h), so only input aimed at the game
// counts.

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

#include <rex/input/input_system.h>
#include <rex/logging.h>

namespace hexic_input_mode {

enum Mode : int { kKeyboardMouse = 0, kController = 1 };

inline std::atomic<int> g_mode{kKeyboardMouse};
inline std::atomic<uint32_t> g_connected_users{0};  // a bit per user with a controller

inline bool UsingController() { return g_mode.load(std::memory_order_relaxed) == kController; }

inline void SetMode(Mode mode, const char* why) {
  if (g_mode.exchange(mode, std::memory_order_relaxed) != mode) {
    REXLOG_INFO("[input] prompts for the {} ({})",
                mode == kController ? "controller" : "keyboard and mouse", why);
  }
}

// ---- the controller itself ----

using rex::input::ControllerFamily;

inline std::atomic<rex::input::InputSystem*> g_input{nullptr};  // set once, as the game starts
inline bool g_test_pad = false;  // a simulated pad is attached (sdl_test_pad, tests only)
inline std::atomic<int> g_family{int(ControllerFamily::kNone)};

// The make of the controller used last, for its buttons' names and symbols.
inline ControllerFamily Family() { return ControllerFamily(g_family.load(std::memory_order_relaxed)); }

inline void NoteFamily(uint32_t user) {
  auto* input = g_input.load(std::memory_order_acquire);
  ControllerFamily family = input ? input->GetControllerFamily(user) : ControllerFamily::kNone;
  if (family == ControllerFamily::kNone) return;
  if (family == ControllerFamily::kOther) {
    // Not one SDL knows: RecompLauncher may (RECOMPLAUNCHER_PAD).
    static const bool playstation = [] {
      const char* pad = std::getenv("RECOMPLAUNCHER_PAD");
      return pad && std::strcmp(pad, "playstation") == 0;
    }();
    if (playstation) family = ControllerFamily::kPlayStation;
  }
  if (g_family.exchange(int(family), std::memory_order_relaxed) != int(family)) {
    static constexpr const char* kNames[] = {"no", "Xbox", "PlayStation", "Nintendo", "Steam Deck", "other"};
    REXLOG_INFO("[input] {} controller prompts (user {})", kNames[int(family)], user);
  }
}

// Every controller together, whatever its make or slot, for the PC dialogs (the
// game's own input is off while one is open). Same button bits as XInput.
struct Pads {
  bool connected = false;
  uint16_t buttons = 0;
  int16_t lx = 0, ly = 0;
  uint8_t left_trigger = 0, right_trigger = 0;
};
inline Pads ReadPads() {
  Pads pads;
  auto* input = g_input.load(std::memory_order_acquire);
  if (!input) return pads;
  for (uint32_t user = 0; user < 4; ++user) {
    rex::input::X_INPUT_STATE state = {};
    if (!input->GetControllerState(user, &state)) continue;
    pads.connected = true;
    const uint16_t buttons = state.gamepad.buttons;
    const int16_t lx = state.gamepad.thumb_lx, ly = state.gamepad.thumb_ly;
    pads.buttons |= buttons;
    if (std::abs(int(lx)) > std::abs(int(pads.lx))) pads.lx = lx;
    if (std::abs(int(ly)) > std::abs(int(pads.ly))) pads.ly = ly;
    if (state.gamepad.left_trigger > pads.left_trigger) pads.left_trigger = state.gamepad.left_trigger;
    if (state.gamepad.right_trigger > pads.right_trigger) pads.right_trigger = state.gamepad.right_trigger;
    if (buttons != 0 || std::abs(int(lx)) > 16000 || std::abs(int(ly)) > 16000) NoteFamily(user);
  }
  return pads;
}

// The game's texts name the buttons ("Press A to continue."). `text` with its
// lone A and X as printed on this make of pad, in the text's language (code:
// "en", "de" ...). Buttons go by place: the bottom one is A.
inline std::string ButtonNames(const std::string& text, ControllerFamily family, const char* language) {
  const char *a = "A", *x = "X";
  if (family == ControllerFamily::kNintendo) {
    a = "B";
    x = "Y";
  } else if (family == ControllerFamily::kPlayStation) {
    struct Names {
      const char *language, *cross, *square;
    };
    static constexpr Names kNames[] = {{"de", "Kreuz", "Quadrat"}, {"es", "Cruz", "Cuadrado"},
                                       {"fr", "Croix", "Carr\xC3\xA9"}, {"it", "Croce", "Quadrato"},
                                       {"pt", "Cruz", "Quadrado"}};
    a = "Cross";
    x = "Square";
    for (const Names& names : kNames) {
      if (std::strcmp(language, names.language) == 0) a = names.cross, x = names.square;
    }
  }
  auto part_of_word = [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c & 0x80);
  };
  std::string out;
  for (size_t i = 0; i < text.size(); ++i) {
    const bool lone = (text[i] == 'A' || text[i] == 'X') && (i == 0 || !part_of_word(text[i - 1])) &&
                      (i + 1 == text.size() || !part_of_word(text[i + 1]));
    if (lone) {
      out += text[i] == 'A' ? a : x;
    } else {
      out += text[i];
    }
  }
  return out;
}

// Every form a pad prompt can have been written in, by an earlier start.
inline constexpr ControllerFamily kWordings[] = {ControllerFamily::kXbox, ControllerFamily::kPlayStation,
                                                 ControllerFamily::kNintendo};

// Game thread: one pad poll's controller report for `user`.
inline void NoteController(uint32_t user, bool connected, bool active) {
  if (active) NoteFamily(user);
  if (user < 32) {
    const uint32_t bit = 1u << user;
    const uint32_t before = g_connected_users.load(std::memory_order_relaxed);
    const uint32_t after = connected ? (before | bit) : (before & ~bit);
    if (after != before) {
      g_connected_users.store(after, std::memory_order_relaxed);
      if (!before && after) {
        NoteFamily(user);
        SetMode(kController, "controller connected");
      }
      if (before && !after) SetMode(kKeyboardMouse, "controller disconnected");
    }
  }
  if (active) SetMode(kController, "controller used");
}

// UI thread: a key or a mouse button went down in the game window.
inline void NoteKeyboardMouse() { SetMode(kKeyboardMouse, "keyboard or mouse used"); }

// UI thread: the mouse moved in the game window. Only a deliberate move counts
// (8 px from where it last rested), not a nudge of the desk.
class MouseMoves {
 public:
  void Note(int32_t x, int32_t y) {
    if (!anchored_) {
      anchored_ = true;
      ax_ = x;
      ay_ = y;
      return;
    }
    if (std::abs(x - ax_) + std::abs(y - ay_) >= 8) {
      ax_ = x;
      ay_ = y;
      NoteKeyboardMouse();
    }
  }

 private:
  bool anchored_ = false;
  int32_t ax_ = 0, ay_ = 0;
};

}  // namespace hexic_input_mode
