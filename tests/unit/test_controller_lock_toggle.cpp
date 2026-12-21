#include "src/controller_lock_toggle.h"

#include <gtest/gtest.h>

namespace {
  using controller_lock::toggle_state_t;
  constexpr unsigned left_control = 0xA2;
  constexpr unsigned left_alt = 0xA4;
  constexpr unsigned mouse_left = 0x01;

  TEST(ControllerLockToggle, UnlocksAndRelocksWithoutRepeating) {
    toggle_state_t state;
    state.begin({});
    EXPECT_TRUE(state.is_locked());
    EXPECT_TRUE(state.keyboard('Z', true).consumed);
    EXPECT_TRUE(state.mapped_keys()['Z']);
    EXPECT_TRUE(state.keyboard(left_control, true).consumed);
    EXPECT_TRUE(state.keyboard(left_alt, true).consumed);
    const auto unlock = state.keyboard('M', true);
    EXPECT_TRUE(unlock.consumed);
    EXPECT_TRUE(unlock.lock_changed);
    EXPECT_FALSE(state.is_locked());
    EXPECT_FALSE(state.mapped_keys()['Z']);
    EXPECT_FALSE(state.keyboard('M', true).lock_changed);
    EXPECT_TRUE(state.keyboard('M', false).consumed);
    EXPECT_FALSE(state.keyboard(left_control, false).consumed);
    EXPECT_FALSE(state.keyboard(left_alt, false).consumed);
    EXPECT_FALSE(state.keyboard('Z', false).consumed);
    EXPECT_FALSE(state.keyboard('Q', true).consumed);
    EXPECT_FALSE(state.mapped_keys()['Q']);
    EXPECT_FALSE(state.keyboard(left_control, true).consumed);
    EXPECT_FALSE(state.keyboard(left_alt, true).consumed);
    const auto relock = state.keyboard('M', true);
    EXPECT_TRUE(relock.consumed);
    EXPECT_TRUE(relock.lock_changed);
    EXPECT_TRUE(state.is_locked());
    EXPECT_FALSE(state.keyboard('M', true).lock_changed);
    EXPECT_TRUE(state.keyboard('M', false).consumed);
    // Modifiers and other keys pressed while unlocked must release normally.
    EXPECT_FALSE(state.keyboard(left_control, false).consumed);
    EXPECT_FALSE(state.keyboard(left_alt, false).consumed);
    EXPECT_FALSE(state.keyboard('Q', false).consumed);
    EXPECT_TRUE(state.keyboard('Q', true).consumed);
    EXPECT_TRUE(state.mapped_keys()['Q']);
  }

  TEST(ControllerLockToggle, PreHeldKeyboardAndMouseReleaseNormally) {
    toggle_state_t state;
    toggle_state_t::key_array held {};
    held['Z'] = true;
    held[mouse_left] = true;
    state.begin(held);
    EXPECT_FALSE(state.keyboard('Z', true).consumed);
    EXPECT_FALSE(state.mapped_keys()['Z']);
    EXPECT_FALSE(state.keyboard('Z', false).consumed);
    EXPECT_TRUE(state.keyboard('Z', true).consumed);
    EXPECT_FALSE(state.button(mouse_left, false));
    EXPECT_TRUE(state.button(mouse_left, true));
    EXPECT_TRUE(state.mapped_keys()[mouse_left]);
  }

  TEST(ControllerLockToggle, MousePressForwardedThroughRelock) {
    toggle_state_t state;
    state.begin({});
    state.keyboard(left_control, true);
    state.keyboard(left_alt, true);
    state.keyboard('M', true);
    state.keyboard('M', false);
    EXPECT_FALSE(state.is_locked());
    EXPECT_FALSE(state.button(mouse_left, true));
    state.keyboard('M', true);
    state.keyboard('M', false);
    EXPECT_TRUE(state.is_locked());
    EXPECT_FALSE(state.button(mouse_left, false));
    EXPECT_TRUE(state.button(mouse_left, true));
    EXPECT_TRUE(state.mapped_keys()[mouse_left]);
  }

  TEST(ControllerLockToggle, ResetClearsAllLocalState) {
    toggle_state_t state;
    state.begin({});
    state.keyboard('Z', true);
    state.button(mouse_left, true);
    state.reset();
    EXPECT_FALSE(state.is_locked());
    EXPECT_FALSE(state.mapped_keys()['Z']);
    EXPECT_FALSE(state.mapped_keys()[mouse_left]);
  }

  TEST(ControllerLockToggle, OrdinaryMWithoutChordDoesNotToggle) {
    toggle_state_t state;
    state.begin({});
    EXPECT_FALSE(state.keyboard('M', true).lock_changed);
    EXPECT_TRUE(state.is_locked());
    EXPECT_FALSE(state.keyboard('M', false).lock_changed);
    EXPECT_TRUE(state.is_locked());
  }
}
