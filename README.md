# ShortCutTranslator

The [Teensy 2.0 sketch](ShortCutTranslator/ShortCutTranslator.ino) reads one byte at a time from `Serial1` at 9600 8N1. Uppercase `P` sends **Alt+P** and uppercase `S` sends **Ctrl+Alt+S**. Each press gets a separate release report. All other bytes are ignored.

Read [How `void loop()` works](loop-explained.md) for a step-by-step walkthrough of the sketch, including a flowchart and an example input sequence.

The general project description can be found [here](teensy-rs232-usb-keyboard.md).

## Build

Install [Teensy support for Arduino](https://www.pjrc.com/teensy/td_download.html) and open `ShortCutTranslator/ShortCutTranslator.ino`. Select **Teensy 2.0**, **16 MHz** for the standard 5 V board, and **Keyboard + Mouse + Joystick** under USB Type. Click **Verify** to compile.

With Arduino CLI, run these commands from the repository root. The empty post-build hook skips launching Teensy Loader for a compile-only build.

```powershell
arduino-cli core update-index --additional-urls https://www.pjrc.com/teensy/package_teensy_index.json
arduino-cli core install teensy:avr@1.62.0 --additional-urls https://www.pjrc.com/teensy/package_teensy_index.json
arduino-cli compile --fqbn teensy:avr:teensy2:usb=hid,speed=16 --build-property 'recipe.hooks.postbuild.1.pattern=' --output-dir build ShortCutTranslator
```

## Test on the board

1. Disconnect the serial source. Upload from the IDE or open `build/ShortCutTranslator.ino.hex` in Teensy Loader and program the board.
2. Verify the [wiring and supply voltage](teensy-rs232-usb-keyboard.md#53-wiring). **Never connect RS-232 directly to pin 7.** On a standard 5 V board, connect the logic output of a [MAX232 receiver](https://www.ti.com/product/MAX232) to [pin 7](https://www.pjrc.com/teensy/td_uart.html).
3. Save your work and focus a keyboard event viewer. Once the keyboard appears, send `PSPP` at a slow rate. Expect Alt+P, Ctrl+Alt+S and two distinct Alt+P presses, with every key released between them. Lowercase letters and line endings should produce no events.

The sketch clears the UART buffer while USB is unavailable and once more when it first observes a connection. Wait until enumeration finishes before sending commands. There is no flow control. Check the maximum reliable rate with the actual sender and host application using the [acceptance tests](teensy-rs232-usb-keyboard.md#8-acceptance-tests).

## Test without hardware

In the VS Code PowerShell terminal, run this from the repository root.

```powershell
.\test.cmd
```

The script compiles and runs the sketch with simulated UART and keyboard objects. It checks all byte values, repeated commands, idle periods and USB reconnects. A successful run prints `Bridge tests passed.` The first build can take a minute while Zig builds its C++ libraries.

The script uses `.tools\zig\zig.exe` if present, then looks for `g++` or `zig` on PATH. The local compiler is excluded from Git. On a fresh checkout without a compiler, download [Zig 0.14.1 for Windows x86_64](https://ziglang.org/download/0.14.1/zig-x86_64-windows-0.14.1.zip) and extract the contents of the archive's top-level folder into `.tools\zig\` so that `zig.exe` and `lib\` sit together there.
