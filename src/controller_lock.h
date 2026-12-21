/**
 * @file src/controller_lock.h
 * @brief Pure, platform-independent local controller input mapping and merging.
 */
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace controller_lock {
  struct local_input_t {
    bool up {}, down {}, left {}, right {};
    std::uint32_t buttons {};
    bool left_trigger {}, right_trigger {};
    int mouse_dx {}, mouse_dy {};
  };

  struct pad_state_t {
    std::uint32_t buttonFlags {};
    std::uint8_t lt {}, rt {};
    std::int16_t lsX {}, lsY {}, rsX {}, rsY {};
    bool operator==(const pad_state_t &) const = default;
  };

  inline std::int16_t axis(double value) {
    return static_cast<std::int16_t>(std::lround(std::clamp(value, -32767.0, 32767.0)));
  }

  inline pad_state_t map(const local_input_t &input, int mouse_gain) {
    pad_state_t state {};
    state.buttonFlags = input.buttons;
    state.lt = input.left_trigger ? 255 : 0;
    state.rt = input.right_trigger ? 255 : 0;
    const auto x = static_cast<int>(input.right) - static_cast<int>(input.left);
    const auto y = static_cast<int>(input.up) - static_cast<int>(input.down);
    const auto scale = x && y ? 32767.0 / std::sqrt(2.0) : 32767.0;
    state.lsX = axis(x * scale);
    state.lsY = axis(y * scale);

    const double gain = std::clamp(mouse_gain, 50, 10000);
    double rx = static_cast<double>(input.mouse_dx) * gain;
    double ry = -static_cast<double>(input.mouse_dy) * gain;
    const double length = std::hypot(rx, ry);
    if (length > 32767.0) {
      rx *= 32767.0 / length;
      ry *= 32767.0 / length;
    }
    state.rsX = axis(rx);
    state.rsY = axis(ry);
    return state;
  }

  // Buttons from both devices are preserved; the larger trigger wins.
  // Local movement takes priority per stick only while it is non-neutral.
  // Never feed the merged state back into the stored remote or local state.
  template<class Pad>
  Pad merge(Pad remote, const pad_state_t &local) {
    remote.buttonFlags |= local.buttonFlags;
    remote.lt = std::max(remote.lt, local.lt);
    remote.rt = std::max(remote.rt, local.rt);
    if (local.lsX || local.lsY) {
      remote.lsX = local.lsX;
      remote.lsY = local.lsY;
    }
    if (local.rsX || local.rsY) {
      remote.rsX = local.rsX;
      remote.rsY = local.rsY;
    }
    return remote;
  }
}
