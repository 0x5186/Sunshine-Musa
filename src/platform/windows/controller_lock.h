/**
 * @file src/platform/windows/controller_lock.h
 * @brief Experimental opt-in desktop input capture. No driver installation.
 */
#pragma once

#ifndef NOMINMAX
  #define NOMINMAX
#endif
#include <Windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <future>
#include <mutex>
#include <thread>
#include <utility>

#include "src/controller_lock.h"
#include "src/controller_lock_toggle.h"
#include "src/platform/common.h"

namespace controller_lock {
  // Hooks execute on their own message-loop thread. They only update small
  // snapshots; Sunshine's existing input worker is the sole gamepad writer.
  class capture_t {
  public:
    capture_t() = default;
    capture_t(const capture_t &) = delete;
    capture_t &operator=(const capture_t &) = delete;
    ~capture_t() {
      stop();
    }

    bool start() {
      stop();
      std::promise<bool> started;
      auto result = started.get_future();
      worker = std::thread([this, promise = std::move(started)]() mutable {
        MSG message {};
        PeekMessageW(&message, nullptr, 0, 0, PM_NOREMOVE);
        thread_id.store(GetCurrentThreadId());
        current = this;
        {
          std::lock_guard guard {mutex};
          toggle_state_t::key_array held {};
          // Let keys already held before activation release normally.
          for (unsigned key = 0; key < held.size(); ++key) {
            held[key] = (GetAsyncKeyState(static_cast<int>(key)) & 0x8000) != 0;
          }
          toggler.begin(held);
          dx = dy = 0;
        }
        auto keyboard = SetWindowsHookExW(WH_KEYBOARD_LL, keyboard_proc, GetModuleHandleW(nullptr), 0);
        auto mouse = SetWindowsHookExW(WH_MOUSE_LL, mouse_proc, GetModuleHandleW(nullptr), 0);
        const bool ok = keyboard && mouse;
        heartbeat.store(GetTickCount64());
        active.store(ok);
        promise.set_value(ok);
        if (ok) {
          while (GetMessageW(&message, nullptr, 0, 0) > 0) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
          }
        }
        active.store(false);
        if (mouse) {
          UnhookWindowsHookEx(mouse);
        }
        if (keyboard) {
          UnhookWindowsHookEx(keyboard);
        }
        current = nullptr;
        thread_id.store(0);
      });
      if (!result.get()) {
        stop();
        return false;
      }
      return true;
    }

    void stop() {
      active.store(false);
      if (worker.joinable()) {
        if (auto id = thread_id.load()) {
          PostThreadMessageW(id, WM_QUIT, 0, 0);
        }
        worker.join();
      }
      std::lock_guard guard {mutex};
      toggler.reset();
      dx = dy = 0;
    }

    // A false result means the hooks failed or the input worker stalled.
    // While unlocked, hooks remain available only for the toggle shortcut.
    bool poll(local_input_t &out, bool &locked) {
      if (!is_active()) {
        return false;
      }
      std::lock_guard guard {mutex};
      if (!active.load()) {
        return false;
      }
      heartbeat.store(GetTickCount64());
      out = {};
      locked = toggler.is_locked();
      if (!locked) {
        dx = dy = 0;
        return true;
      }
      const auto &keys = toggler.mapped_keys();
      out.up = keys['Z'];
      out.left = keys['Q'];
      out.down = keys['S'];
      out.right = keys['D'];
      if (keys[VK_SPACE]) out.buttons |= platf::A;
      if (keys['R']) out.buttons |= platf::X;
      if (keys['F']) out.buttons |= platf::Y;
      if (keys[VK_ESCAPE]) out.buttons |= platf::B;
      if (keys[VK_LSHIFT] || keys[VK_RSHIFT]) out.buttons |= platf::LEFT_STICK;
      if (keys['E']) out.buttons |= platf::RIGHT_BUTTON;
      if (keys['A']) out.buttons |= platf::LEFT_BUTTON;
      if (keys[VK_UP]) out.buttons |= platf::DPAD_UP;
      if (keys[VK_DOWN]) out.buttons |= platf::DPAD_DOWN;
      if (keys[VK_LEFT]) out.buttons |= platf::DPAD_LEFT;
      if (keys[VK_RIGHT]) out.buttons |= platf::DPAD_RIGHT;
      if (keys[VK_RETURN]) out.buttons |= platf::START;
      if (keys[VK_TAB]) out.buttons |= platf::BACK;
      out.right_trigger = keys[VK_LBUTTON];
      out.left_trigger = keys[VK_RBUTTON];
      out.mouse_dx = dx;
      out.mouse_dy = dy;
      dx = dy = 0;
      return true;
    }

  private:
    inline static thread_local capture_t *current = nullptr;
    std::thread worker;
    std::atomic<DWORD> thread_id {};
    std::atomic<bool> active {};
    std::atomic<ULONGLONG> heartbeat {};
    std::mutex mutex;
    toggle_state_t toggler;
    int dx {}, dy {};

    bool is_active() {
      if (!active.load()) {
        return false;
      }
      // Fail open if Sunshine's input queue stops being serviced.
      const auto last = heartbeat.load();
      if (GetTickCount64() - last > 750) {
        active.store(false);
        return false;
      }
      return true;
    }

    static LRESULT CALLBACK keyboard_proc(int code, WPARAM message, LPARAM param) {
      auto *self = current;
      if (code != HC_ACTION || !self || !self->is_active()) {
        return CallNextHookEx(nullptr, code, message, param);
      }
      const auto &event = *reinterpret_cast<const KBDLLHOOKSTRUCT *>(param);
      if (event.flags & LLKHF_INJECTED) {
        return CallNextHookEx(nullptr, code, message, param);
      }
      const bool down = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
      if (!down && message != WM_KEYUP && message != WM_SYSKEYUP) {
        return CallNextHookEx(nullptr, code, message, param);
      }
      bool consume = false;
      {
        std::lock_guard guard {self->mutex};
        if (self->active.load()) {
          const auto result = self->toggler.keyboard(event.vkCode, down);
          consume = result.consumed;
          if (result.lock_changed) {
            // Clear previous mouse movement immediately when changing modes.
            self->dx = self->dy = 0;
          }
        }
      }
      return consume ? 1 : CallNextHookEx(nullptr, code, message, param);
    }

    static LRESULT CALLBACK mouse_proc(int code, WPARAM message, LPARAM param) {
      auto *self = current;
      if (code != HC_ACTION || !self || !self->is_active()) {
        return CallNextHookEx(nullptr, code, message, param);
      }
      const auto &event = *reinterpret_cast<const MSLLHOOKSTRUCT *>(param);
      if (event.flags & LLMHF_INJECTED) {
        return CallNextHookEx(nullptr, code, message, param);
      }
      bool consume = false;
      {
        std::lock_guard guard {self->mutex};
        if (self->active.load()) {
          switch (message) {
            case WM_MOUSEMOVE: {
              if (!self->toggler.is_locked()) {
                break;
              }
              POINT cursor {};
              if (GetCursorPos(&cursor)) {
                // Screen-coordinate approximation; raw-input-aware games and
                // cursor clipping need separate compatibility testing.
                self->dx = std::clamp(self->dx + static_cast<int>(event.pt.x - cursor.x), -1024, 1024);
                self->dy = std::clamp(self->dy + static_cast<int>(event.pt.y - cursor.y), -1024, 1024);
              }
              consume = true;
              break;
            }
            case WM_LBUTTONDOWN:
            case WM_LBUTTONUP:
              consume = self->toggler.button(VK_LBUTTON, message == WM_LBUTTONDOWN);
              break;
            case WM_RBUTTONDOWN:
            case WM_RBUTTONUP:
              consume = self->toggler.button(VK_RBUTTON, message == WM_RBUTTONDOWN);
              break;
            case WM_MBUTTONDOWN:
            case WM_MBUTTONUP:
              consume = self->toggler.button(VK_MBUTTON, message == WM_MBUTTONDOWN);
              break;
            case WM_XBUTTONDOWN:
            case WM_XBUTTONUP:
              consume = self->toggler.button(HIWORD(event.mouseData) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2,
                                  message == WM_XBUTTONDOWN);
              break;
            case WM_MOUSEWHEEL:
            case WM_MOUSEHWHEEL:
              consume = self->toggler.is_locked();
              break;
          }
        }
      }
      return consume ? 1 : CallNextHookEx(nullptr, code, message, param);
    }
  };
}
