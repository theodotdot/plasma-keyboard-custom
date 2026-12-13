<!--
  SPDX-FileCopyrightText: 2026 plasma-keyboard-custom contributors

  SPDX-License-Identifier: CC0-1.0
-->

# niri input path

How a key on the on-screen keyboard reaches the focused client under
`PLASMA_KEYBOARD_NIRI=1`, and why the path looks the way it does.

## From key to client

niri does not expose input-method-unstable-v1, so Qt Virtual Keyboard has no
platform input context and no input method (`"input method is not set"`). The
application fills both gaps itself:

```
on-screen key
  -> QVirtualKeyboardInputEngine::virtualKeyPress()/virtualKeyRelease()
  -> NiriInputMethod::keyEvent(key, text, modifiers)          [src/niriinputmethod.cpp]
  -> InputListenerItem::sendKeyEvent(key, text, modifiers)    [src/inputlisteneritem.cpp]
  -> keyPressEvent()/keyReleaseEvent()
  -> uinput device "plasma-keyboard-custom Meta"
  -> compositor -> focused client (and compositor-global shortcuts)
```

`main.qml` installs `PlasmaKeyboard.NiriInputMethod` as the input engine's
input method in `Component.onCompleted`. Codes with no keycode on the niri
keymap are committed as text through input-method-v2, or dropped with a
warning.

The gamepad (`GamepadHandler`) and the voice panel use the same
`sendKeyEvent()` sink, so all input sources share one transport.

## Why virtual keys do not go through `QCoreApplication::sendEvent()`

When the focus object is the application's own `InputListenerItem`, the key is
handed to `sendKeyEvent()` directly. Sending a `QKeyEvent` to the focus object
instead lets it pass through Qt Virtual Keyboard's platform input context
filter (`PlatformInputContext::eventFilter()` ->
`QVirtualKeyboardInputContextPrivate::filterEvent()`), which — because the app
sets `VirtualKeyboardSettings.arrowKeyNavigationEnabled = true` for the gamepad
— treats the arrow keys **and `Qt::Key_Return`** as keyboard navigation while
the input panel is visible:

```cpp
if (Settings::instance()->arrowKeyNavigationEnabled()) {
    if ((key >= Qt::Key_Left && key <= Qt::Key_Down) || key == Qt::Key_Return) {
        if (type == QEvent::KeyPress && platformInputContext->isInputPanelVisible()) {
            activeNavigationKeys += key;
            emit navigationKeyPressed(key, keyEvent->isAutoRepeat());
            return true;          // consumes the event
        }
        ...
```

The on-screen Enter key was therefore swallowed: the synthetic Return became
`navigationKeyPressed/Released`, and with no key highlighted nothing happened.
The gamepad RT/Enter binding kept working because it calls `sendKeyEvent()`
directly, bypassing the filter.

Other focus objects (a text field in the keyboard's own UI, for example) still
receive a normal `QKeyEvent` pair, so they keep standard Qt behaviour.

## Enter carries no Shift

In niri mode `InputListenerItem` has no input context, so
`inputMethodQuery(Qt::ImHints)` returns nothing (`ImEnabled` is false) and Qt
Virtual Keyboard cannot see `ImhNoAutoUppercase`. Its uppercase state can be
active when the panel opens, and `Keyboard.qml` tags every key with
`ShiftModifier` while `uppercased` is true. `EnterKey.text` is `"\n"`, so the
on-screen Enter would arrive as Shift+Enter.

`NiriInputMethod::keyEvent()` clears `ShiftModifier` for `Qt::Key_Return` and
`Qt::Key_Enter`, so every Enter path (on-screen, gamepad RT, voice panel)
sends a plain Enter. Letter keys keep their modifier: `sendUinputKey()` derives
Shift/AltGr from the character and the keymap as well.

## Verifying the transport

The keyboard creates one uinput device named `plasma-keyboard-custom Meta`
(recreated on every start, so find its `eventN` node again after a restart).
Watch it with any evdev reader while tapping the on-screen keys:

- `,` -> `KEY_COMMA` (51)
- `q` -> `KEY_Q` (16); Shift then `q` -> `KEY_LEFTSHIFT` + `KEY_Q`
- Enter -> `KEY_ENTER` (28) with no Shift around it

`toggleKeyboard` on the session bus shows/hides the panel without a text
client:

```sh
gdbus call --session \
  --dest org.kde.plasma.keyboard.custom \
  --object-path /org/kde/plasma/keyboard \
  --method org.kde.plasma.keyboard.custom.toggleKeyboard
```

The on-screen Enter is the bottom-right key of the default layout; on the
Thor's lower panel a tap there is the end-to-end check.

## Keyboard height

The height is a runtime setting, not a build option:
`keyboardHeightPercent` (default 42, KCM slider 20–80) as a percentage of the
screen the keyboard is on. The KCM writes it to `[General]` in
`~/.config/plasmakeyboardrc`; `SettingsReloader` re-reads the file (200 ms
debounce) and the style's `targetKeyboardHeight` follows, so no restart is
needed.

On the Thor it is set to **46** — about 10% taller than the default 42
(42 x 1.1 = 46.2; the setting is an integer percentage). To change it:

```sh
kwriteconfig6 --file plasmakeyboardrc --group General --key keyboardHeightPercent 46
```

or use *Keyboard height (%)* in the settings page.
