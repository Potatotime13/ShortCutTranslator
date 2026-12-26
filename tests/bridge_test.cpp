// Exercise the sketch with an in-memory UART and keyboard. No real key events.
#include <cassert>
#include <cstdint>
#include <deque>
#include <utility>
#include <vector>

#define ARDUINO_TEENSY2
#define USB_HID
constexpr uint16_t MODIFIERKEY_CTRL = 0xE001;
constexpr uint16_t MODIFIERKEY_ALT = 0xE004;
constexpr uint16_t KEY_P = 0xF013;
constexpr uint16_t KEY_S = 0xF016;

bool Serial = false;
struct FakeUart {
  uint32_t baud = 0;
  std::deque<int> bytes;

  void begin(uint32_t rate) { baud = rate; }
  void clear() { bytes.clear(); }
  int available() { return bytes.size(); }
  int read() {
    if (bytes.empty()) return -1;
    int byte = bytes.front();
    bytes.pop_front();
    return byte;
  }
} Serial1;

using Report = std::pair<uint8_t, uint8_t>;  // modifiers, key usage
struct FakeKeyboard {
  Report state;
  std::vector<Report> reports;

  void set_modifier(uint16_t value) { state.first = static_cast<uint8_t>(value); }
  void set_key1(uint8_t value) { state.second = value; }
  void send_now() { reports.push_back(state); }
  void releaseAll() {
    state = {};
    send_now();
  }
} Keyboard;

#include "../ShortCutTranslator/ShortCutTranslator.ino"

static void checkReports(const std::vector<Report>& expected) {
  // Allow one poll per byte, then one idle poll to catch extra reports.
  const int count = Serial1.available();
  for (int i = 0; i <= count; ++i) loop();
  assert(!Serial1.available());
  assert(Keyboard.reports == expected);
  assert(Keyboard.state == Report{});
  Keyboard.reports.clear();
}

int main() {
  const Report altP{0x04, 0x13}, ctrlAltS{0x05, 0x16}, up{};
  setup();
  assert(Serial1.baud == 9600);
  checkReports({});

  Serial1.bytes = {'P', 'S'};
  Serial = true;
  checkReports({});  // Buffered during enumeration.

  for (int i = 0; i <= 255; ++i) {
    Serial1.bytes.push_back(i);
    if (i == 0x50) checkReports({altP, up});
    else if (i == 0x53) checkReports({ctrlAltS, up});
    else checkReports({});
  }

  Serial1.bytes = {'P', 'S', 'P', 'P', 'p', 's', '\r', '\n', 'S', 'S'};
  checkReports({altP, up, ctrlAltS, up, altP, up, altP, up,
                ctrlAltS, up, ctrlAltS, up});

  Serial = false;
  Serial1.bytes = {'P'};
  checkReports({});
  Serial1.bytes = {'S'};
  Serial = true;
  checkReports({});
  Serial1.bytes = {'P'};
  checkReports({altP, up});

  setup();  // USB already configured when the UART starts.
  Serial1.bytes = {'S'};
  checkReports({ctrlAltS, up});
}
