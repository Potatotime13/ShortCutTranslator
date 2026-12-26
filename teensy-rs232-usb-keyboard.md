# Teensy 2.0 — RS-232 to USB Keyboard Bridge

## 1. Project Overview

The goal of this project is to develop a small hardware and firmware interface that converts incoming serial commands from an external RS-232 device into USB keyboard shortcuts on a host PC.

A Teensy 2.0 development board is connected to the PC via USB. It must enumerate as a standard USB Human Interface Device (HID) keyboard, allowing the operating system to interpret its output as ordinary keyboard input. Simultaneously, the Teensy must monitor its hardware UART for incoming ASCII characters and translate specific characters into predefined keyboard shortcuts.

The external serial interface uses RS-232 electrical signaling, which is not directly compatible with the Teensy's logic-level UART. Therefore, a suitable RS-232 transceiver is required between the external device and the Teensy.

## 2. Functional Requirements

| Incoming ASCII character | Hexadecimal value | USB keyboard shortcut |
| --- | --- | --- |
| `P` | `0x50` | `Alt + P` |
| `S` | `0x53` | `Ctrl + Alt + S` |

- The Teensy shall continuously monitor hardware UART 1 (`Serial1`) on receive pin 7.
- Upon receiving an uppercase `P` or `S`, it shall generate the corresponding USB HID key combination.
- The modifier keys and letter key shall be pressed together and subsequently released to prevent stuck keys.
- Each matching received byte shall trigger one shortcut, including repeated occurrences of the same character.
- All other incoming bytes, including lowercase letters, carriage returns and line feeds, shall be ignored by default.
- The device shall not send unsolicited keyboard input at startup or while idle.
- No custom PC-side application or serial-to-keyboard software is required for basic operation; the host must support USB HID keyboards.

The command mapping operates on individual bytes. No message framing, delimiter, checksum or acknowledgement is required under the initial specification.

## 3. Serial Communication Configuration

| Parameter | Value |
| --- | --- |
| Interface | Hardware UART 1 (`Serial1`) |
| Receive pin | Teensy 2.0 pin 7 (`RXD1` / `PD2`) |
| Transmit pin | Teensy 2.0 pin 8 (`TXD1` / `PD3`), not required initially |
| Baud rate | 9600 baud |
| Data bits | 8 |
| Parity | None |
| Stop bits | 1 |
| Configuration shorthand | 9600 8N1 |
| Flow control | None assumed; confirm with the external device |
| Command encoding | ASCII |

The USB connection and hardware UART are independent interfaces. In the Teensyduino environment, `Serial1` must be used for communication on the physical UART pins; `Serial` refers to USB serial communication rather than the UART.

## 4. System Architecture

```text
External RS-232 device                Teensy 2.0                 Host PC
+-----------------+     +--------+    +--------------------+    +------------+
| RS-232 TX       | --> | RS-232 | -> | UART 1 RX (pin 7)  |    | USB HID    |
| 9600 baud, 8N1  |     | to TTL |    | Command processing | -> | Keyboard   |
+-----------------+     +--------+    +--------------------+    +------------+
                         MAX232          USB keyboard HID          USB cable
                         or equivalent
```

The RS-232 transceiver converts the incoming electrical signal. The Teensy's firmware interprets the recovered ASCII data and generates keyboard reports over USB.

## 5. Electrical Interface and Level Conversion

### 5.1 RS-232 vs. logic-level UART

Although both interfaces can carry the same asynchronous serial data, their electrical characteristics differ:

| Characteristic | RS-232 | Teensy 2.0 UART (standard 5 V configuration) |
| --- | --- | --- |
| Logical 1 / idle (mark) | Negative voltage | Logic high, approximately 5 V |
| Logical 0 (space) | Positive voltage | Logic low, approximately 0 V |
| Typical signal swing | Bipolar, often approximately ±5 V to ±12 V | Approximately 0–5 V |
| Direct connection | Not compatible with GPIO | Logic-level input |

RS-232 receivers normally interpret voltages below −3 V as a mark and voltages above +3 V as a space. The relevant RS-232 signal levels must not be applied directly to the Teensy's UART input, as they can exceed its electrical ratings and damage the microcontroller. The polarity also differs, so a simple resistor voltage divider is not an appropriate solution.

### 5.2 Recommended solution: RS-232 transceiver

Use a MAX232-based RS-232-to-TTL converter or an equivalent transceiver rated for the Teensy's actual supply and logic voltage. A MAX232 is suitable for the standard 5 V Teensy 2.0 configuration. A suitably configured MAX3232-based module is an alternative, especially if a board has been modified to operate at 3.3 V.

The transceiver performs both voltage-level conversion and signal inversion in hardware. A preassembled module simplifies the design by including the required charge-pump capacitors and power-supply circuitry. If using a bare IC, follow the manufacturer's reference circuit and capacitor specifications for the exact part, including supply decoupling.

### 5.3 Wiring

The following connections apply to a non-isolated MAX232 receiver using a standard 5 V Teensy 2.0:

| Source | Destination | Purpose |
| --- | --- | --- |
| External device RS-232 TX | MAX232 `R1IN` | Incoming RS-232 signal |
| MAX232 `R1OUT` | Teensy pin 7 (`RXD1`) | Converted logic-level signal |
| External device signal ground | Converter GND | Signal reference |
| Teensy GND | Converter GND | Common ground |
| Teensy 5 V supply | Converter VCC | Converter power, if the selected module supports 5 V and USB power is sufficient |
| Teensy USB port | Host PC USB port | Keyboard data and board power |

Only one receive channel is needed. Leave the UART transmit signal unused unless communication back to the RS-232 device is added later. Unused transceiver inputs should be treated as specified in the selected component's datasheet.

Connector pin assignments must be verified before wiring. A DE-9 (often called DB9) connector may use different transmit and receive assignments depending on whether the external device is configured as DTE or DCE. Do not rely solely on labels such as `TX` and `RX` on converter modules; verify whether they refer to the RS-232 side or the TTL side and to which direction.

If the external equipment has a potentially different ground potential or an electrically noisy environment, assess whether galvanic isolation and additional ESD protection are required instead of directly joining the grounds.

## 6. Firmware Design

### 6.1 Development environment

- Target board: original Teensy 2.0 based on the ATmega32U4 (not Teensy++ 2.0 or a newer Teensy model).
- Programming language: C/C++.
- Recommended environment: Arduino IDE with a Teensyduino version that supports Teensy 2.0.
- USB configuration: select a USB type supporting the keyboard interface (e.g. `USB Keyboard` or the equivalent option in the installed version). The host may also detect additional HID interfaces, depending on the selected USB configuration.
- Use the appropriate host keyboard layout and verify the resulting shortcuts in the intended application.

Teensy 2.0 is a discontinued board; verify that the chosen development toolchain still supports the exact hardware before starting implementation.

### 6.2 Processing logic

1. Initialize the hardware UART with `Serial1.begin(9600)` using the default 8N1 format.
2. Allow the host to complete USB enumeration before accepting commands for HID output.
3. Continuously check `Serial1.available()` and read incoming bytes with `Serial1.read()`.
4. If the received byte is `P`, send the Alt modifier together with the P key.
5. If the received byte is `S`, send the Ctrl and Alt modifiers together with the S key.
6. Send a release report after each shortcut so that subsequent commands are independent.
7. Ignore all other bytes and return to monitoring the UART.

Illustrative pseudocode:

```text
initialize USB HID keyboard
initialize UART1 (9600, 8N1)
wait until USB HID is ready

loop forever:
    while UART1 has received bytes:
        command = UART1.read()

        if command == 'P':
            send_key_press(ALT, KEY_P)
            send_all_keys_released()

        else if command == 'S':
            send_key_press(CTRL | ALT, KEY_S)
            send_all_keys_released()
```

The Teensyduino keyboard API provides `Keyboard.set_modifier()`, `Keyboard.set_key1()` and `Keyboard.send_now()` for explicitly controlling USB key reports. These can be used to send the required combination followed by a report with all keys and modifiers cleared. Prefer explicit HID key codes over typing the literal strings `Alt+P` or `Ctrl+Alt+S`.

### 6.3 Timing and robustness

- Keep the main receive loop responsive to prevent the UART receive buffer from overflowing.
- Avoid unnecessarily long delays between key reports. If the host application requires a minimum key hold or inter-command interval, determine it through testing.
- The external device's maximum command rate must be established. At 9600 8N1, the serial stream can carry approximately 960 bytes per second; the host may not process shortcuts at the same rate. If commands arrive in bursts, consider a queue, source-side pacing or flow control rather than silently dropping commands.
- Define how to handle data arriving before USB is ready or when the PC disconnects. The safe initial behavior is to discard commands received while HID output is unavailable, rather than replaying stale commands on reconnection.
- USB keyboard shortcuts act on the currently focused application or on OS-level shortcuts. The application behavior must be verified separately from successful HID transmission. On some keyboard layouts or applications, Ctrl+Alt can interact with AltGr behavior.

## 7. Required Hardware

- 1 × Teensy 2.0 development board.
- 1 × USB data cable (Mini-B on the original Teensy 2.0).
- 1 × RS-232-to-logic-level converter module (MAX232 or compatible alternative).
- Appropriate RS-232 connector/cable for the external device.
- Jumper wires, soldered connections or a suitable prototype PCB.
- Optional: status LED or logic analyzer for debugging and validation.

## 8. Acceptance Tests

| Test | Input or condition | Expected result |
| --- | --- | --- |
| USB detection | Connect Teensy to PC | The PC recognizes a USB HID keyboard. |
| Idle | No serial input | No keyboard events occur. |
| P command | Send `P` (`0x50`) | Exactly one `Alt + P` shortcut is sent and all keys are released. |
| S command | Send `S` (`0x53`) | Exactly one `Ctrl + Alt + S` shortcut is sent and all keys are released. |
| Other characters | Send `p`, `s`, `X`, CR or LF | No keyboard shortcuts are sent. |
| Sequential input | Send `PSP` at a supported command rate | Shortcuts occur in the same order as the received bytes. |
| Repeated input | Send `PP` | Two distinct `Alt + P` shortcuts occur. |
| Reset/reconnect | Restart the Teensy or reconnect USB | Normal operation resumes without stuck modifiers or unwanted startup keystrokes. |
| Electrical validation | Connect the external device through the converter | Correct logic levels are present at pin 7, and serial characters are received without corruption. |
| Target application | Send both supported commands while the intended application has focus | The application's expected shortcut actions are triggered. |

Use a serial test source configured for 9600 8N1 and a safe keyboard-event viewer or the intended application's test environment. Confirm electrical connections and output levels before connecting the RS-232 source to the Teensy through the converter. Save any open work before testing keyboard shortcuts.

## 9. Open Questions and Assumptions

The following details should be confirmed before final implementation:

- Is the Teensy 2.0 operating at its standard 5 V logic level or has it been modified to use 3.3 V?
- What is the external device's RS-232 connector, pin assignment and DTE/DCE configuration?
- Does the transmitting device require hardware flow control, and how frequently can commands arrive?
- Is the PC's target application already configured to respond to the two requested shortcuts?
- Are uppercase ASCII commands strictly required, or should lowercase commands also be accepted?
- Should commands received during USB disconnection be discarded or buffered?

The initial design assumes uppercase commands, one-way serial communication, standard 5 V operation, no hardware flow control and no intentional command buffering across USB disconnections.

## 10. Technical References

- PJRC — [Teensy 2.0 board and documentation](https://www.pjrc.com/store/teensy.html)
- PJRC — [Teensy 2.0 pinout (Arduino numbering)](https://www.pjrc.com/teensy/card2b_rev5_web.pdf)
- PJRC — [Using hardware UART ports with Teensy](https://www.pjrc.com/teensy/td_uart.html)
- PJRC — [USB keyboard functions in Teensyduino](https://www.pjrc.com/teensy/td_keyboard.html)
- Texas Instruments — [MAX232 product page and datasheet](https://www.ti.com/product/MAX232)

