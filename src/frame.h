#ifndef VSCP_RAWETH_FRAME_H
#define VSCP_RAWETH_FRAME_H

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include <vscp.h>

namespace raweth {

constexpr std::size_t header_size = 35;
constexpr std::size_t max_frame_size = header_size + VSCP_MAX_DATA;
using Frame = std::array<uint8_t, max_frame_size>;

inline std::size_t max_data(uint16_t vscp_class)
{
  return vscp_class < 512 ? 8 : vscp_class < 1024 ? 24 : VSCP_MAX_DATA;
}

inline uint16_t read16(const uint8_t *p)
{
  return (static_cast<uint16_t>(p[0]) << 8) | p[1];
}

inline uint32_t read32(const uint8_t *p)
{
  return (static_cast<uint32_t>(p[0]) << 24) |
         (static_cast<uint32_t>(p[1]) << 16) |
         (static_cast<uint32_t>(p[2]) << 8) | p[3];
}

inline void write16(uint8_t *p, uint16_t value)
{
  p[0] = static_cast<uint8_t>(value >> 8);
  p[1] = static_cast<uint8_t>(value);
}

inline void write32(uint8_t *p, uint32_t value)
{
  p[0] = static_cast<uint8_t>(value >> 24);
  p[1] = static_cast<uint8_t>(value >> 16);
  p[2] = static_cast<uint8_t>(value >> 8);
  p[3] = static_cast<uint8_t>(value);
}

inline bool encode(const vscpEvent &event, const std::array<uint8_t, 6> &mac,
                   uint16_t subaddr, Frame &frame, std::size_t &length)
{
  if (event.sizeData > max_data(event.vscp_class) ||
      (event.sizeData != 0 && event.pdata == nullptr)) {
    return false;
  }
  frame.fill(0);
  std::fill_n(frame.begin(), 6, 0xff);
  std::copy(mac.begin(), mac.end(), frame.begin() + 6);
  frame[12] = 0x25;
  frame[13] = 0x7e;
  frame[14] = 1;
  frame[15] = static_cast<uint8_t>(event.head & VSCP_HEADER_PRIORITY_MASK);
  write16(frame.data() + 19, subaddr);
  write32(frame.data() + 21, event.timestamp);
  write32(frame.data() + 25, event.obid);
  write16(frame.data() + 29, event.vscp_class);
  write16(frame.data() + 31, event.vscp_type);
  write16(frame.data() + 33, event.sizeData);
  if (event.sizeData) {
    std::memcpy(frame.data() + header_size, event.pdata, event.sizeData);
  }
  length = header_size + event.sizeData;
  return true;
}

inline bool decode(const uint8_t *frame, std::size_t length, vscpEventEx &event)
{
  if (length < header_size || frame[12] != 0x25 || frame[13] != 0x7e || frame[14] != 1) {
    return false;
  }
  const uint16_t vscp_class = read16(frame + 29);
  const uint16_t size = read16(frame + 33);
  if (size > max_data(vscp_class) || size > length - header_size) {
    return false;
  }
  event = {};
  event.head = frame[15] & VSCP_HEADER_PRIORITY_MASK;
  std::fill_n(event.GUID, 7, 0xff);
  event.GUID[7] = 0xfe;
  std::memcpy(event.GUID + 8, frame + 6, 6);
  std::memcpy(event.GUID + 14, frame + 19, 2);
  event.timestamp = read32(frame + 21);
  event.obid = read32(frame + 25);
  event.vscp_class = vscp_class;
  event.vscp_type = read16(frame + 31);
  event.sizeData = size;
  std::memcpy(event.data, frame + header_size, size);
  return true;
}

} // namespace raweth

#endif
