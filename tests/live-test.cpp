#include "../src/frame.h"

#include <pcap.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <future>
#include <thread>

extern "C" long VSCPOpen(const char *, const unsigned char *);
extern "C" int VSCPClose(long);
extern "C" int VSCPWrite(long, const vscpEvent *, unsigned long);
extern "C" int VSCPRead(long, vscpEvent *, unsigned long);

int main()
{
  const unsigned char guid[16] = {};
  const long automatic = VSCPOpen("{\"interface\":\"lo\"}", guid);
  if (!automatic || VSCPClose(automatic) != VSCP_ERROR_SUCCESS) {
    std::fprintf(stderr, "Unable to resolve loopback interface MAC\n");
    return 1;
  }
  const long handle = VSCPOpen(
    "{\"interface\":\"lo\",\"localmac\":\"02:00:00:00:00:01\","
    "\"filter\":\"0,1024,4660,-\",\"mask\":\"0,65535,65535,-\"}", guid);
  if (!handle) {
    std::fprintf(stderr, "Unable to open driver on loopback (CAP_NET_RAW required)\n");
    return 1;
  }
  char error[PCAP_ERRBUF_SIZE] = {};
  pcap_t *peer = pcap_open_live("lo", 65536, 1, 100, error);
  if (!peer || pcap_setnonblock(peer, 1, error)) {
    std::fprintf(stderr, "Unable to open loopback peer: %s\n", error);
    if (peer) pcap_close(peer);
    VSCPClose(handle);
    return 1;
  }

  uint8_t value = 0x5a;
  vscpEvent event = {};
  event.vscp_class = 1024;
  event.vscp_type = 0x1234;
  event.sizeData = 1;
  event.pdata = &value;
  const std::array<uint8_t, 6> remote = {0x02, 0, 0, 0, 0, 2};
  raweth::Frame frame;
  std::size_t length = 0;
  bool ok = raweth::encode(event, remote, 0x1234, frame, length) &&
            pcap_sendpacket(peer, frame.data(), static_cast<int>(length)) == 0;
  if (ok) {
    ok = VSCPWrite(handle, nullptr, 0) == VSCP_ERROR_PARAMETER &&
         VSCPRead(handle, nullptr, 0) == VSCP_ERROR_PARAMETER;
  }
  vscpEvent received = {};
  if (ok) {
    ok = VSCPRead(handle, &received, 5000) == VSCP_ERROR_SUCCESS &&
         received.vscp_class == event.vscp_class && received.vscp_type == event.vscp_type &&
         received.sizeData == 1 && received.pdata && received.pdata[0] == value &&
         received.GUID[14] == 0x12 && received.GUID[15] == 0x34;
  }
  delete[] received.pdata;
  if (ok) ok = VSCPWrite(handle, &event, 1000) == VSCP_ERROR_SUCCESS;
  bool found = false;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (ok && !found && std::chrono::steady_clock::now() < deadline) {
    pcap_pkthdr *header = nullptr;
    const u_char *packet = nullptr;
    int status = pcap_next_ex(peer, &header, &packet);
    if (status < 0) {
      ok = false;
      break;
    }
    if (status == 0) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      continue;
    }
    const std::array<uint8_t, 6> local = {0x02, 0, 0, 0, 0, 1};
    vscpEventEx decoded = {};
    found = header->caplen >= raweth::header_size &&
            std::memcmp(packet + 6, local.data(), local.size()) == 0 &&
            raweth::decode(packet, header->caplen, decoded) &&
            decoded.vscp_type == event.vscp_type && decoded.sizeData == 1 &&
            decoded.data[0] == value;
  }
  pcap_close(peer);
  vscpEvent pending = {};
  while (VSCPRead(handle, &pending, 0) == VSCP_ERROR_SUCCESS) {
    delete[] pending.pdata;
    pending = {};
  }
  auto waiter = std::async(std::launch::async, [handle] {
    vscpEvent blocked = {};
    int result = VSCPRead(handle, &blocked, 10000);
    delete[] blocked.pdata;
    return result;
  });
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  if (VSCPClose(handle) != VSCP_ERROR_SUCCESS ||
      waiter.wait_for(std::chrono::seconds(2)) != std::future_status::ready ||
      waiter.get() != VSCP_ERROR_NOT_OPEN) ok = false;
  if (!ok || !found) {
    std::fprintf(stderr, "Loopback driver send/receive failed\n");
    return 1;
  }
  return 0;
}
