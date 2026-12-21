#include "src/controller_lock.h"

#include <gtest/gtest.h>

namespace {
  using namespace controller_lock;

  TEST(ControllerLock, NormalizesDiagonalAndCancelsOppositeDirections) {
    local_input_t input {};
    input.up = true;
    EXPECT_EQ(map(input, 1400).lsY, 32767);
    input.right = true;
    const auto diagonal = map(input, 1400);
    EXPECT_EQ(diagonal.lsX, 23170);
    EXPECT_EQ(diagonal.lsY, 23170);
    input.left = true;
    input.down = true;
    const auto opposite = map(input, 1400);
    EXPECT_EQ(opposite.lsX, 0);
    EXPECT_EQ(opposite.lsY, 0);
  }

  TEST(ControllerLock, MergesButtonsAndTriggersWithoutOverwritingRemoteStick) {
    const pad_state_t remote {0x2000, 90, 20, 100, 200, 300, 400};
    local_input_t input {};
    input.buttons = 0x1000;
    input.right_trigger = true;
    input.mouse_dx = 10;
    input.mouse_dy = -5;
    const auto merged = merge(remote, map(input, 1400));
    EXPECT_EQ(merged.buttonFlags, 0x3000);
    EXPECT_EQ(merged.lt, 90);
    EXPECT_EQ(merged.rt, 255);
    EXPECT_EQ(merged.lsX, 100);
    EXPECT_EQ(merged.lsY, 200);
    EXPECT_EQ(merged.rsX, 14000);
    EXPECT_EQ(merged.rsY, 7000);
    EXPECT_EQ(merge(remote, map({}, 1400)), remote);
  }

  TEST(ControllerLock, SaturatesMouseVectorAndResetsWhenNoMotion) {
    local_input_t input {};
    input.mouse_dx = 100000;
    input.mouse_dy = 100000;
    const auto saturated = map(input, 1400);
    EXPECT_EQ(saturated.rsX, 23170);
    EXPECT_EQ(saturated.rsY, -23170);
    EXPECT_EQ(map({}, 1400), pad_state_t {});
  }

  TEST(ControllerLock, LocalStickPriorityEndsWhenKeysReleased) {
    const pad_state_t remote {0, 0, 0, -5000, 10000, 0, 0};
    local_input_t input {};
    input.up = true;
    const auto merged = merge(remote, map(input, 1400));
    EXPECT_EQ(merged.lsX, 0);
    EXPECT_EQ(merged.lsY, 32767);
    EXPECT_EQ(merge(remote, map({}, 1400)), remote);
  }
}
