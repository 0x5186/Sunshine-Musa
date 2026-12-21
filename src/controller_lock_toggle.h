/**
 * @file src/controller_lock_toggle.h
 * @brief Portable state machine for the session-scoped Controller Lock shortcut.
 */
#pragma once

#include <array>
#include <cstddef>

namespace controller_lock {
  class toggle_state_t {
  public:
    static constexpr std::size_t key_count = 256;
    using key_array = std::array<bool, key_count>;

    struct key_result_t {
      bool consumed {};
      bool lock_changed {};
    };

    void begin(const key_array &held) {
      physical = held;
      forwarded = held;
      mapped.fill(false);
      shortcut_held = false;
      locked = true;
    }

    void reset() {
      physical.fill(false);
      forwarded.fill(false);
      mapped.fill(false);
      shortcut_held = false;
      locked = false;
    }

    [[nodiscard]] bool is_locked() const {
      return locked;
    }

    [[nodiscard]] const key_array &mapped_keys() const {
      return mapped;
    }

    // True means consume the native event. A down already delivered to the
    // desktop must be followed by its corresponding up, even after re-locking.
    bool button(unsigned vk, bool down) {
      if (vk >= key_count) {
        return false;
      }
      physical[vk] = down;
      if (!locked) {
        forwarded[vk] = down;
        return false;
      }
      if (forwarded[vk]) {
        if (!down) {
          forwarded[vk] = false;
        }
        return false;
      }
      mapped[vk] = down;
      return true;
    }

    key_result_t keyboard(unsigned vk, bool down) {
      if (vk >= key_count) {
        return {};
      }
      // Win32 virtual key values, defined locally to make this logic portable.
      static constexpr unsigned left_control = 0xA2;
      static constexpr unsigned right_control = 0xA3;
      static constexpr unsigned left_alt = 0xA4;
      static constexpr unsigned right_alt = 0xA5;

      const bool ctrl = physical[left_control] || physical[right_control];
      const bool alt = physical[left_alt] || physical[right_alt];

      if (vk == 'M') {
        // Consume M for the entire shortcut press. Auto-repeat must not
        // toggle repeatedly; release is consumed in both lock states.
        if (shortcut_held) {
          physical[vk] = down;
          if (!down) {
            shortcut_held = false;
          }
          return {true, false};
        }
        if (down && !physical[vk] && ctrl && alt) {
          physical[vk] = true;
          shortcut_held = true;
          locked = !locked;
          mapped.fill(false);
          return {true, true};
        }
      }
      return {button(vk, down), false};
    }

  private:
    key_array physical {};
    key_array forwarded {};
    key_array mapped {};
    bool shortcut_held {};
    bool locked {};
  };
}
