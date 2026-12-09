#include "../src/frame.h"
#include "../vscp-demo-esp32-raw-eth/main/demo_frame.h"

#include <algorithm>
#include <array>
#include <cstdio>

int main()
{
  const std::array<uint8_t, 6> mac = {0, 0x26, 0x55, 0xca, 0x1f, 0xda};
  std::array<uint8_t, VSCP_MAX_DATA> data = {};
  for (std::size_t i = 0; i < data.size(); ++i) data[i] = static_cast<uint8_t>(i);

  vscpEvent event = {};
  event.head = 0xa0;
  event.vscp_class = 1024;
  event.vscp_type = 0x1234;
  event.timestamp = 0x89abcdef;
  event.obid = 0xfedcba98;
  event.sizeData = data.size();
  event.pdata = data.data();
  raweth::Frame frame;
  std::size_t length = 0;
  vscpEventEx decoded = {};

  if (!raweth::encode(event, mac, 0x1234, frame, length) ||
      length != raweth::max_frame_size ||
      !raweth::decode(frame.data(), length, decoded) ||
      decoded.head != 0xa0 || decoded.vscp_class != event.vscp_class ||
      decoded.vscp_type != event.vscp_type || decoded.timestamp != event.timestamp ||
      decoded.obid != event.obid || decoded.sizeData != event.sizeData ||
      !std::equal(data.begin(), data.end(), decoded.data) ||
      !std::equal(mac.begin(), mac.end(), decoded.GUID + 8) ||
      decoded.GUID[14] != 0x12 || decoded.GUID[15] != 0x34) {
    std::fprintf(stderr, "Ethernet event round-trip failed\n");
    return 1;
  }
  if (raweth::decode(frame.data(), length - 1, decoded) ||
      raweth::decode(frame.data(), raweth::header_size - 1, decoded)) {
    std::fprintf(stderr, "Truncated frame accepted\n");
    return 1;
  }
  event.vscp_class = 10;
  event.sizeData = 9;
  if (raweth::encode(event, mac, 0, frame, length)) {
    std::fprintf(stderr, "Oversized Level I payload accepted\n");
    return 1;
  }
  event.vscp_class = 512;
  event.sizeData = 25;
  if (raweth::encode(event, mac, 0, frame, length)) {
    std::fprintf(stderr, "Oversized encapsulated Level I payload accepted\n");
    return 1;
  }
  event.vscp_class = 1024;
  event.sizeData = 1;
  event.pdata = nullptr;
  if (raweth::encode(event, mac, 0, frame, length)) {
    std::fprintf(stderr, "Missing payload accepted\n");
    return 1;
  }

  uint8_t button[DEMO_FRAME_SIZE];
  demo_button_frame(button, mac.data(), 0x12345678, 4, 5);
  if (!raweth::decode(button, sizeof(button), decoded) ||
      decoded.vscp_class != DEMO_CLASS_INFORMATION || decoded.vscp_type != DEMO_TYPE_BUTTON ||
      decoded.timestamp != 0x12345678 || decoded.sizeData != 7 ||
      decoded.data[0] != 1 || decoded.data[1] != 4 || decoded.data[2] != 5 ||
      decoded.data[3] || decoded.data[4] || decoded.data[5] || decoded.data[6] ||
      !std::equal(mac.begin(), mac.end(), decoded.GUID + 8)) {
    std::fputs("Demo button frame incompatible with driver\n", stderr);
    return 1;
  }

  uint8_t control_data[] = {0, 4, 5};
  event = {};
  event.vscp_class = DEMO_CLASS_CONTROL;
  event.vscp_type = DEMO_TYPE_TURN_ON;
  event.sizeData = sizeof(control_data);
  event.pdata = control_data;
  bool on = false;
  if (!raweth::encode(event, mac, 0, frame, length) ||
      !demo_led_command(frame.data(), length, 4, 5, &on) || !on ||
      demo_led_command(frame.data(), length, 3, 5, &on) ||
      demo_led_command(frame.data(), length - 1, 4, 5, &on) ||
      demo_led_command(frame.data(), DEMO_HEADER_SIZE - 1, 4, 5, &on)) {
    std::fputs("Demo TurnOn command validation failed\n", stderr);
    return 1;
  }
  control_data[1] = 255;
  control_data[2] = 255;
  event.vscp_type = DEMO_TYPE_TURN_OFF;
  if (!raweth::encode(event, mac, 0, frame, length) ||
      !demo_led_command(frame.data(), length, 4, 5, &on) || on) {
    std::fputs("Demo wildcard TurnOff command failed\n", stderr);
    return 1;
  }
  frame[33] = 0;
  frame[34] = 9;
  if (demo_led_command(frame.data(), frame.size(), 4, 5, &on)) {
    std::fputs("Demo accepted oversized Level I payload\n", stderr);
    return 1;
  }
  return 0;
}
