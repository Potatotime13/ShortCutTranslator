// Teensy 2.0, USB Type "Keyboard + Mouse + Joystick".
#if !defined(ARDUINO_TEENSY2) || !defined(USB_HID)
#error "Select Teensy 2.0 and USB Type: Keyboard + Mouse + Joystick"
#endif

static bool usbReady;

void setup() {
  // In the AVR USB_HID core, Serial's bool conversion reports USB configuration.
  usbReady = Serial;
  Serial1.begin(9600);  // 8N1, RX on pin 7 via the RS-232 receiver.
}

static void sendShortcut(uint16_t modifiers, uint16_t key) {
  Keyboard.set_modifier(modifiers);
  // Teensyduino tags KEY_* in the high byte. set_key1 takes the HID usage.
  Keyboard.set_key1(static_cast<uint8_t>(key));
  Keyboard.send_now();
  Keyboard.releaseAll();
}

void loop() {
  const bool configured = Serial;
  if (!configured || !usbReady) {
    // Also discard bytes that arrived between the last offline poll and resume.
    Serial1.clear();
    usbReady = configured;
    return;
  }

  if (!Serial1.available()) return;

  switch (Serial1.read()) {
    case 'P':
      sendShortcut(MODIFIERKEY_ALT, KEY_P);
      break;
    case 'S':
      sendShortcut(MODIFIERKEY_CTRL | MODIFIERKEY_ALT, KEY_S);
      break;
  }
}
