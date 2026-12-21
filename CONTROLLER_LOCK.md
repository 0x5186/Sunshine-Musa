# Controller Lock — experimental Windows V1

This opt-in feature converts ordinary host desktop input into the first
streamed virtual gamepad while Sunshine has a live controller connection.
It uses Sunshine's existing gamepad update path (ViGEmBus or Virtual HID);
it does not create another gamepad or install a driver.

## Enable and test

1. Keep a backup of your normal Sunshine installation and its configuration.
   This branch is based on the fork's current master, not the exact installed
   2026.1209.32134 prerelease.
2. Build the Windows version of this branch using the project's usual build
   process. Do not replace a working installation until the build and smoke
   tests have passed.
3. In the web UI, open Configuration → Input and enable **Controller Lock
   (experimental)**. Alternatively, set `controller_lock = enabled` and
   optionally `controller_lock_mouse_gain = 1400` in the Sunshine configuration.
   Save and restart Sunshine, then reconnect Moonlight.
4. Start a stream with the touch controller. Use a standard gamepad tester
   (for example, Windows' game controller properties) to verify inputs from
   both devices on the same controller. Verify release and the emergency
   shortcut before trying any game.
5. Press **Ctrl+Alt+M** at any time to restore desktop input. Start a new
   stream to re-arm it. Ending a stream or freeing its controller also releases
   the mapping. Disable the option and restart Sunshine to opt out permanently.

## Default mapping (AZERTY)

| Local input | Controller |
|---|---|
| Z / Q / S / D | Left stick |
| Mouse movement | Right stick |
| Left / right click | RT / LT |
| Space | A |
| Escape | B |
| R / F | X / Y |
| Shift | L3 |
| A / E | LB / RB |
| Arrow keys | D-pad |
| Enter / Tab | Start / Back |

Buttons combine by OR; triggers use the largest value; local non-neutral
movement takes priority independently on each stick. A local release restores
the underlying Moonlight state. Mouse movement uses a gain of 1400 stick units
per desktop pixel by default (range 50–10000).

## Limitations and safeguards

- Controller Lock is off by default, Windows only, and attempts to arm only
  once per connection when the primary controller exists. The first active
  mapping owns local input; there is no multi-client routing yet.
- Desktop hooks run on a dedicated message-loop thread. Sunshine's normal
  input worker sends the combined reports. If hook installation fails or
  the worker's heartbeat stalls, capture fails open. Already-held keys are
  allowed to release normally. Injected input and secure desktop input are
  not intercepted. Normal session cleanup neutralizes local and remote state.
- Low-level hooks affect the ordinary desktop input path and cannot promise
  that all Raw Input or exclusive-input applications stop seeing physical
  devices. Hook availability also depends on the interactive Windows desktop.
  No anti-cheat compatibility or bypass is provided; use only where permitted.
- Mouse movement is an initial screen-coordinate approximation, not hardware
  Raw Input; cursor clipping and acceleration may affect it. Input is sampled
  every 8 ms; very short key taps can be missed. Unmapped ordinary desktop
  keys, clicks, and wheel events are consumed while locked.
- Button bindings are fixed in this first version. Settings persist in
  Sunshine; synchronization with Moonlight's named profiles is not included.
- The portable mapper has automated tests. The Windows capture and real
  session lifecycle still need a Windows build and hands-on validation.
