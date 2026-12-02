#pragma once
/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2015 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 *
 * @modified    Tom Clay, 2026 - Adapted for ReXGlue runtime
 */

#include <atomic>
#include <cstdint>

#include <rex/assert.h>
#include <rex/types.h>

namespace rex::input {

enum X_INPUT_CAPS {
  X_INPUT_CAPS_FFB_SUPPORTED = 0x0001,
  X_INPUT_CAPS_WIRELESS = 0x0002,
  X_INPUT_CAPS_VOICE_SUPPORTED = 0x0004,
  X_INPUT_CAPS_PMD_SUPPORTED = 0x0008,
  X_INPUT_CAPS_NO_NAVIGATION = 0x0010,
};

enum X_INPUT_DEVTYPE {
  XINPUT_DEVTYPE_GAMEPAD = 0x00000001,
  XINPUT_DEVTYPE_KEYBOARD = 0x00000002,
};

enum X_INPUT_FLAG {
  X_INPUT_FLAG_GAMEPAD = 0x00000001,
};

enum X_INPUT_GAMEPAD_BUTTON {
  X_INPUT_GAMEPAD_DPAD_UP = 0x0001,
  X_INPUT_GAMEPAD_DPAD_DOWN = 0x0002,
  X_INPUT_GAMEPAD_DPAD_LEFT = 0x0004,
  X_INPUT_GAMEPAD_DPAD_RIGHT = 0x0008,
  X_INPUT_GAMEPAD_START = 0x0010,
  X_INPUT_GAMEPAD_BACK = 0x0020,
  X_INPUT_GAMEPAD_LEFT_THUMB = 0x0040,
  X_INPUT_GAMEPAD_RIGHT_THUMB = 0x0080,
  X_INPUT_GAMEPAD_LEFT_SHOULDER = 0x0100,
  X_INPUT_GAMEPAD_RIGHT_SHOULDER = 0x0200,
  X_INPUT_GAMEPAD_GUIDE = 0x0400,
  X_INPUT_GAMEPAD_A = 0x1000,
  X_INPUT_GAMEPAD_B = 0x2000,
  X_INPUT_GAMEPAD_X = 0x4000,
  X_INPUT_GAMEPAD_Y = 0x8000,
};

// For VK_PAD, use ui::VirtualKey.

enum X_INPUT_KEYSTROKE_FLAGS {
  X_INPUT_KEYSTROKE_KEYDOWN = 0x0001,
  X_INPUT_KEYSTROKE_KEYUP = 0x0002,
  X_INPUT_KEYSTROKE_REPEAT = 0x0004,
};

struct X_INPUT_GAMEPAD {
  be<uint16_t> buttons;
  uint8_t left_trigger;
  uint8_t right_trigger;
  be<int16_t> thumb_lx;
  be<int16_t> thumb_ly;
  be<int16_t> thumb_rx;
  be<int16_t> thumb_ry;
};
static_assert_size(X_INPUT_GAMEPAD, 12);

struct X_INPUT_STATE {
  be<uint32_t> packet_number;
  X_INPUT_GAMEPAD gamepad;
};
static_assert_size(X_INPUT_STATE, sizeof(X_INPUT_GAMEPAD) + 4);

struct X_INPUT_VIBRATION {
  be<uint16_t> left_motor_speed;
  be<uint16_t> right_motor_speed;
};
static_assert_size(X_INPUT_VIBRATION, 4);

struct X_INPUT_CAPABILITIES {
  uint8_t type;
  uint8_t sub_type;
  be<uint16_t> flags;
  X_INPUT_GAMEPAD gamepad;
  X_INPUT_VIBRATION vibration;
};
static_assert_size(X_INPUT_CAPABILITIES, sizeof(X_INPUT_GAMEPAD) + sizeof(X_INPUT_VIBRATION) + 4);

// https://msdn.microsoft.com/en-us/library/windows/desktop/microsoft.directx_sdk.reference.xinput_keystroke(v=vs.85).aspx
struct X_INPUT_KEYSTROKE {
  be<uint16_t> virtual_key;
  be<uint16_t> unicode;
  be<uint16_t> flags;
  uint8_t user_index;
  uint8_t hid_code;
};
static_assert_size(X_INPUT_KEYSTROKE, 8);

// Only player 1 (user index 0) has a signed-in profile, so the device the
// player uses must be player 1 whatever slot the host gives it. Windows
// numbers XInput pads in connection order: a second pad, a virtual pad (Steam
// Input, DS4Windows) or a reconnect can leave the player's pad in slot 2-4,
// the game then asks whether that player is signed in and its sign-in prompt
// loops. The first slot that presses a button becomes player 1 by swapping
// with slot 1 for the session; player 1's device gone for kReleaseMs releases
// the choice so the next device used takes over.
class PlayerOneMap {
 public:
  static constexpr uint32_t kSlots = 4;
  static constexpr uint64_t kReleaseMs = 2000;

  // Host slot for a game player, and game player for a host slot (a swap).
  uint32_t Map(uint32_t index) const {
    const int slot = slot_.load(std::memory_order_acquire);
    if (index >= kSlots || slot <= 0) return index;
    if (index == 0) return uint32_t(slot);
    return index == uint32_t(slot) ? 0 : index;
  }
  // The first host slot with a button down becomes player 1. True when this
  // call made the choice.
  bool ObserveButtons(uint32_t host, uint16_t buttons) {
    if (!buttons || host >= kSlots || slot_.load(std::memory_order_acquire) >= 0) return false;
    int expected = -1;
    return slot_.compare_exchange_strong(expected, int(host), std::memory_order_acq_rel);
  }
  // Whether player 1's device answered this poll. True when this call
  // released the choice after kReleaseMs without it.
  bool ObservePlayerOneConnected(bool connected, uint64_t now_ms) {
    if (slot_.load(std::memory_order_acquire) < 0) return false;
    if (connected) {
      lost_since_ms_.store(0, std::memory_order_relaxed);
      return false;
    }
    const uint64_t since = lost_since_ms_.load(std::memory_order_relaxed);
    if (!since) {
      lost_since_ms_.store(now_ms ? now_ms : 1, std::memory_order_relaxed);
      return false;
    }
    if (now_ms - since < kReleaseMs) return false;
    lost_since_ms_.store(0, std::memory_order_relaxed);
    slot_.store(-1, std::memory_order_release);
    return true;
  }
  // Host slot of player 1's device, or -1 before any device was used.
  int player_one_slot() const { return slot_.load(std::memory_order_acquire); }

 private:
  std::atomic<int> slot_{-1};
  std::atomic<uint64_t> lost_since_ms_{0};
};

}  // namespace rex::input
