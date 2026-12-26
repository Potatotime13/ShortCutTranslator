# How `void loop()` works

Open [ShortCutTranslator.ino](ShortCutTranslator/ShortCutTranslator.ino) alongside this guide. We'll follow a byte from the serial input to the keyboard report the PC receives.

## 1. Start once, then repeat

The Arduino runtime calls [`setup()`](ShortCutTranslator/ShortCutTranslator.ino#L8) once when the Teensy starts.

```cpp
void setup() {
  // In the AVR USB_HID core, Serial's bool conversion reports USB configuration.
  usbReady = Serial;
  Serial1.begin(9600);  // 8N1, RX on pin 7 via the RS-232 receiver.
}
```

The similar names `Serial` and `Serial1` refer to two different interfaces.

| Name | What it does in this sketch |
| --- | --- |
| `Serial` | Tells us whether the PC has configured the Teensy's USB connection in the selected USB HID mode. |
| `Serial1` | Receives bytes from the external device through the hardware UART on pin 7 at 9600 baud. |

After `setup()` finishes, the runtime calls [`loop()`](ShortCutTranslator/ShortCutTranslator.ino#L22) over and over. One call is one **iteration**. Each iteration processes at most one command.

In `void loop()`, the word `void` means the function returns no value. The empty parentheses mean it takes no arguments.

## 2. Check the USB connection

```cpp
const bool configured = Serial;
```

This line takes a snapshot of the USB status at the start of the iteration.

| Part | Meaning |
| --- | --- |
| `bool` | A type with two possible values, `true` and `false`. |
| `configured` | The name of the variable holding this snapshot. |
| `const` | The snapshot stays fixed for this call to `loop()`. The next call takes a fresh snapshot. |

Why do we also need `usbReady`? The sketch declares it outside the functions as `static bool usbReady;`, so it keeps its value between calls. Comparing the two lets us detect when USB has just become available.

## 3. Discard commands while USB is unavailable

```cpp
if (!configured || !usbReady) {
  // Also discard bytes that arrived between the last offline poll and resume.
  Serial1.clear();
  usbReady = configured;
  return;
}
```

The `!` operator flips a true or false value. The `||` operator means **logical OR**, so the block runs if either check is true.

| `configured` now | `usbReady` from the last check | Situation | Action |
| --- | --- | --- | --- |
| `false` | `false` | USB is still unavailable | Clear the buffer and return |
| `false` | `true` | USB just became unavailable | Clear the buffer and return |
| `true` | `false` | USB just became available | Clear the buffer and return |
| `true` | `true` | USB is ready | Check for incoming bytes |

The **receive buffer** is a waiting line for incoming bytes. Suppose the external device sends `PPSSP` while USB is unavailable. Replaying all five shortcuts when the PC reconnects could trigger unexpected actions.

1. `Serial1.clear()` discards every byte currently waiting in the buffer.
2. `usbReady = configured;` remembers the current USB status for the next iteration.
3. `return;` ends this call to `loop()`. The runtime calls it again immediately.

The extra clear on reconnection catches bytes that arrived after the last offline check. It can also discard a byte sent just as USB becomes ready, so wait for the keyboard to appear on the PC before sending commands.

## 4. Check whether a byte is waiting

```cpp
if (!Serial1.available()) return;
```

`Serial1.available()` counts the bytes waiting in the receive buffer. Checking the count leaves the bytes in place.

| Buffer contents | Count | What happens next |
| --- | --- | --- |
| Empty | 0 | End this iteration |
| `P` | 1 | Read the first byte |
| `PSP` | 3 | Read the first byte |

In a C++ condition, zero counts as false and a nonzero number counts as true. The `!` flips the result. You could write the same check more explicitly.

```cpp
if (Serial1.available() == 0) {
  return;
}
```

## 5. Read one byte and choose a shortcut

```cpp
switch (Serial1.read()) {
  case 'P':
    sendShortcut(MODIFIERKEY_ALT, KEY_P);
    break;
  case 'S':
    sendShortcut(MODIFIERKEY_CTRL | MODIFIERKEY_ALT, KEY_S);
    break;
}
```

`Serial1.read()` removes and returns the oldest byte. If the buffer holds `PSP`, this call returns `P` and leaves `SP` for later iterations.

The `switch` compares that byte with each `case`.

- **Uppercase `P`** calls `sendShortcut()` with Alt and the P key.
- **Uppercase `S`** calls it with Ctrl, Alt and the S key.
- **Any other byte** matches neither case. There is no `default` action, so the sketch ignores lowercase letters, line endings and all other input.

Each `break;` exits the `switch`. The first one keeps the `P` case from continuing into the `S` case. Here the function ends immediately after the `switch`, so the next iteration begins.

### Why does the S command use a single `|`?

Earlier, `||` combined two true-or-false conditions. Here, `|` performs a **bitwise OR**. It combines the modifier flags so that Ctrl and Alt are pressed together. In the low byte of the USB keyboard report, each modifier has its own bit.

```text
Ctrl         00000001
Alt          00000100
             --------
Ctrl | Alt   00000101
```

Both bits are set in the result. The uppercase input byte selects the command, so the Teensy doesn't need to press Shift.

## 6. Send the press and release

Both cases call [`sendShortcut()`](ShortCutTranslator/ShortCutTranslator.ino#L14).

```cpp
static void sendShortcut(uint16_t modifiers, uint16_t key) {
  Keyboard.set_modifier(modifiers);
  // Teensyduino tags KEY_* in the high byte. set_key1 takes the HID usage.
  Keyboard.set_key1(static_cast<uint8_t>(key));
  Keyboard.send_now();
  Keyboard.releaseAll();
}
```

A **keyboard report** is a message that tells the PC which keys are currently down.

1. `Keyboard.set_modifier(modifiers)` prepares Alt or Ctrl+Alt.
2. `Keyboard.set_key1(...)` puts the letter in the first key slot. The cast to `uint8_t` keeps the low eight bits of the Teensyduino key constant, which identify the physical key.
3. `Keyboard.send_now()` sends the modifiers and letter together in one report.
4. `Keyboard.releaseAll()` clears the keys and modifiers and sends a release report.

That release makes repeated commands work. For `PP`, the PC sees **Alt+P down → all keys up → Alt+P down → all keys up**.

## 7. Follow the complete program flow

```mermaid
flowchart TD
    A([Power on]) --> B[Run setup once]
    B --> C[Start loop and read USB status]
    C --> D{USB ready now and at last check?}
    D -- No --> E[Clear UART buffer and save USB status]
    E --> C
    D -- Yes --> F{Any bytes waiting?}
    F -- No --> C
    F -- Yes --> G[Read the oldest byte]
    G --> H{Which byte?}
    H -- P --> I[Press Alt + P]
    H -- S --> J[Press Ctrl + Alt + S]
    H -- Other --> C
    I --> K[Release all keys]
    J --> K
    K --> C
```

## 8. Trace an example by hand

Suppose USB is ready, the buffer already contains `PSPpX`, and no more bytes arrive.

| Iteration | Byte read | Buffer after reading | Keyboard action |
| --- | --- | --- | --- |
| 1 | `P` | `SPpX` | Alt+P, then release |
| 2 | `S` | `PpX` | Ctrl+Alt+S, then release |
| 3 | `P` | `pX` | Alt+P, then release |
| 4 | `p` | `X` | None |
| 5 | `X` | Empty | None |
| 6 onward | None | Empty | None |

Five bytes produced three shortcuts. The Teensy keeps checking USB and the UART while idle, ready for the next byte.

To try the same logic without a board, follow [Test without hardware](README.md#test-without-hardware). The [test code](tests/bridge_test.cpp) simulates incoming bytes and checks the press and release reports.
