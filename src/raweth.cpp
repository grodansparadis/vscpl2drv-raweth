#include "frame.h"

#include <pcap.h>
#include <vscphelper.h>

#include <ifaddrs.h>
#include <net/if.h>
#include <sys/socket.h>
#include <syslog.h>
#include <unistd.h>

#ifdef __APPLE__
#include <net/if_dl.h>
#else
#include <netpacket/packet.h>
#endif

#include <nlohmann/json.hpp>

#include <array>
#include <atomic>
#include <charconv>
#include <cerrno>
#include <cctype>
#include <chrono>
#include <climits>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>

namespace {

using json = nlohmann::json;
constexpr std::size_t max_queue_size = 32000;

struct PcapCloser {
  void operator()(pcap_t *handle) const
  {
    if (handle) pcap_close(handle);
  }
};
using Pcap = std::unique_ptr<pcap_t, PcapCloser>;

bool parse_mac(const std::string &text, std::array<uint8_t, 6> &mac)
{
  unsigned int bytes[6];
  int end = 0;
  if (text.size() != 17) return false;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (i % 3 == 2 ? text[i] != ':' : !std::isxdigit(static_cast<unsigned char>(text[i]))) {
      return false;
    }
  }
  if (
      std::sscanf(text.c_str(), "%2x:%2x:%2x:%2x:%2x:%2x%n",
                  &bytes[0], &bytes[1], &bytes[2], &bytes[3], &bytes[4], &bytes[5], &end) != 6 ||
      end != 17) {
    return false;
  }
  for (std::size_t i = 0; i < mac.size(); ++i) {
    mac[i] = static_cast<uint8_t>(bytes[i]);
  }
  return true;
}

bool valid_filter(const std::string &text)
{
  std::size_t begin = 0;
  for (int field = 0; field < 3; ++field) {
    const std::size_t end = text.find(',', begin);
    if (end == std::string::npos || end == begin) return false;
    const char *first = text.data() + begin;
    const char *last = text.data() + end;
    int base = 10;
    if (last - first > 2 && first[0] == '0' && (first[1] == 'x' || first[1] == 'X')) {
      first += 2;
      base = 16;
    }
    unsigned int value = 0;
    const auto parsed = std::from_chars(first, last, value, base);
    if (parsed.ec != std::errc() || parsed.ptr != last || value > (field == 0 ? 7U : 65535U)) {
      return false;
    }
    begin = end + 1;
  }
  const std::string guid = text.substr(begin);
  if (guid == "-") return true;
  if (guid.size() != 47) return false;
  for (std::size_t i = 0; i < guid.size(); ++i) {
    if (i % 3 == 2 ? guid[i] != ':' : !std::isxdigit(static_cast<unsigned char>(guid[i]))) {
      return false;
    }
  }
  return true;
}

bool interface_mac(const std::string &interface, std::array<uint8_t, 6> &mac)
{
  if (interface.empty() || interface.size() >= IFNAMSIZ) {
    syslog(LOG_ERR, "raweth: invalid interface name");
    return false;
  }
  struct ifaddrs *interfaces = nullptr;
  if (getifaddrs(&interfaces) != 0) {
    syslog(LOG_ERR, "raweth: unable to enumerate interfaces: %s", std::strerror(errno));
    return false;
  }
  bool found = false;
  for (const struct ifaddrs *item = interfaces; item; item = item->ifa_next) {
    if (!item->ifa_addr || interface != item->ifa_name) continue;
#ifdef __APPLE__
    if (item->ifa_addr->sa_family == AF_LINK) {
      const auto *address = reinterpret_cast<const struct sockaddr_dl *>(item->ifa_addr);
      if (address->sdl_alen == mac.size()) {
        std::memcpy(mac.data(), LLADDR(address), mac.size());
        found = true;
        break;
      }
    }
#else
    if (item->ifa_addr->sa_family == AF_PACKET) {
      const auto *address = reinterpret_cast<const struct sockaddr_ll *>(item->ifa_addr);
      if (address->sll_halen == mac.size()) {
        std::memcpy(mac.data(), address->sll_addr, mac.size());
        found = true;
        break;
      }
    }
#endif
  }
  freeifaddrs(interfaces);
  if (!found) syslog(LOG_ERR, "raweth: unable to obtain MAC address for %s", interface.c_str());
  return found;
}

class Driver {
public:
  ~Driver()
  {
    stop();
  }

  bool open(const char *path)
  {
    json config;
    try {
      std::string input(path);
      if (!input.empty() && input.find_first_not_of(" \t\r\n") != std::string::npos &&
          input[input.find_first_not_of(" \t\r\n")] == '{') {
        config = json::parse(input);
      } else {
        std::ifstream file(input);
        if (!file) {
          syslog(LOG_ERR, "raweth: cannot open configuration file %s", path);
          return false;
        }
        file >> config;
      }
      if (!config.is_object()) {
        syslog(LOG_ERR, "raweth: configuration must be a JSON object");
        return false;
      }
      const std::string interface = config.value("interface", std::string("eth0"));
      if (config.contains("localmac")) {
        if (!parse_mac(config.at("localmac").get<std::string>(), mac_)) {
          syslog(LOG_ERR, "raweth: invalid localmac");
          return false;
        }
      } else if (!interface_mac(interface, mac_)) {
        return false;
      }
      if (config.contains("subaddr")) {
        const auto &value = config.at("subaddr");
        if (!value.is_number_integer() || value.get<int64_t>() < 0 || value.get<int64_t>() > 65535) {
          syslog(LOG_ERR, "raweth: subaddr must be an integer from 0 to 65535");
          return false;
        }
        subaddr_ = static_cast<uint16_t>(value.get<int64_t>());
      }
      vscp_clearVSCPFilter(&filter_);
      if (config.contains("filter")) {
        const auto text = config.at("filter").get<std::string>();
        if (!valid_filter(text) || !vscp_readFilterFromString(&filter_, text)) {
          syslog(LOG_ERR, "raweth: invalid VSCP filter");
          return false;
        }
      }
      if (config.contains("mask")) {
        const auto text = config.at("mask").get<std::string>();
        if (!valid_filter(text) || !vscp_readMaskFromString(&filter_, text)) {
          syslog(LOG_ERR, "raweth: invalid VSCP mask");
          return false;
        }
      }

      char error[PCAP_ERRBUF_SIZE] = {};
      receive_.reset(pcap_open_live(interface.c_str(), 65536, 1, 1000, error));
      if (!receive_) {
        syslog(LOG_ERR, "raweth: cannot open %s for capture: %s", interface.c_str(), error);
        return false;
      }
      if (pcap_datalink(receive_.get()) != DLT_EN10MB) {
        syslog(LOG_ERR, "raweth: %s is not an Ethernet interface", interface.c_str());
        return false;
      }
      if (pcap_setnonblock(receive_.get(), 1, error) != 0) {
        syslog(LOG_ERR, "raweth: cannot set nonblocking capture: %s", error);
        return false;
      }
      send_.reset(pcap_open_live(interface.c_str(), 65536, 1, 1000, error));
      if (!send_) {
        syslog(LOG_ERR, "raweth: cannot open %s for sending: %s", interface.c_str(), error);
        return false;
      }
      stopped_ = false;
      worker_ = std::thread(&Driver::capture, this);
      return true;
    } catch (const json::exception &error) {
      syslog(LOG_ERR, "raweth: invalid configuration: %s", error.what());
    } catch (const std::system_error &error) {
      syslog(LOG_ERR, "raweth: unable to start capture thread: %s", error.what());
    }
    return false;
  }

  void stop()
  {
    {
      std::lock_guard<std::mutex> lock(queue_mutex_);
      stopped_ = true;
    }
    ready_.notify_all();
    if (worker_.joinable()) worker_.join();
  }

  int write(const vscpEvent *event)
  {
    if (!event) {
      syslog(LOG_ERR, "raweth: null event passed to write");
      return VSCP_ERROR_PARAMETER;
    }
    if (stopped_) return VSCP_ERROR_NOT_OPEN;
    raweth::Frame frame;
    std::size_t length = 0;
    if (!raweth::encode(*event, mac_, subaddr_, frame, length)) {
      syslog(LOG_ERR, "raweth: invalid event payload");
      return VSCP_ERROR_PARAMETER;
    }
    std::lock_guard<std::mutex> lock(send_mutex_);
    if (stopped_) return VSCP_ERROR_NOT_OPEN;
    if (pcap_sendpacket(send_.get(), frame.data(), static_cast<int>(length)) != 0) {
      syslog(LOG_ERR, "raweth: sending frame failed: %s", pcap_geterr(send_.get()));
      return VSCP_ERROR_WRITE;
    }
    return VSCP_ERROR_SUCCESS;
  }

  int read(vscpEvent *event, unsigned long timeout)
  {
    if (!event) {
      syslog(LOG_ERR, "raweth: null event passed to read");
      return VSCP_ERROR_PARAMETER;
    }
    std::unique_lock<std::mutex> lock(queue_mutex_);
    if (!ready_.wait_for(lock, std::chrono::milliseconds(timeout),
                         [this] { return stopped_ || !queue_.empty(); })) {
      return VSCP_ERROR_TIMEOUT;
    }
    if (queue_.empty()) return VSCP_ERROR_NOT_OPEN;
    const vscpEventEx value = queue_.front();
    queue_.pop_front();
    lock.unlock();
    return vscp_convertEventExToEvent(event, &value) ? VSCP_ERROR_SUCCESS : VSCP_ERROR_MEMORY;
  }

private:
  void capture()
  {
    while (!stopped_) {
      struct pcap_pkthdr *header = nullptr;
      const u_char *data = nullptr;
      const int status = pcap_next_ex(receive_.get(), &header, &data);
      if (status == 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        continue;
      }
      if (status < 0) {
        syslog(LOG_ERR, "raweth: capture failed: %s", pcap_geterr(receive_.get()));
        {
          std::lock_guard<std::mutex> lock(queue_mutex_);
          stopped_ = true;
        }
        ready_.notify_all();
        return;
      }
      if (header->caplen < raweth::header_size ||
          std::memcmp(data + 6, mac_.data(), mac_.size()) == 0) continue;
      vscpEventEx event = {};
      if (!raweth::decode(data, header->caplen, event) ||
          !vscp_doLevel2FilterEx(&event, &filter_)) continue;
      std::lock_guard<std::mutex> lock(queue_mutex_);
      if (queue_.size() >= max_queue_size) {
        syslog(LOG_ERR, "raweth: receive queue is full; frame dropped");
        continue;
      }
      try {
        queue_.push_back(event);
      } catch (const std::bad_alloc &) {
        syslog(LOG_ERR, "raweth: unable to queue received frame");
        stopped_ = true;
        ready_.notify_all();
        return;
      }
      ready_.notify_one();
    }
  }

  std::array<uint8_t, 6> mac_ = {};
  uint16_t subaddr_ = 0;
  vscpEventFilter filter_ = {};
  Pcap receive_;
  Pcap send_;
  std::atomic<bool> stopped_{true};
  std::thread worker_;
  std::mutex send_mutex_;
  std::mutex queue_mutex_;
  std::condition_variable ready_;
  std::deque<vscpEventEx> queue_;
};

std::mutex drivers_mutex;
std::map<long, std::shared_ptr<Driver>> drivers;
long next_handle = 1;

std::shared_ptr<Driver> get_driver(long handle)
{
  std::lock_guard<std::mutex> lock(drivers_mutex);
  auto it = drivers.find(handle);
  return it == drivers.end() ? nullptr : it->second;
}

} // namespace

extern "C" long VSCPOpen(const char *config, const unsigned char *guid)
{
  if (!config || !guid) {
    syslog(LOG_ERR, "raweth: configuration and GUID are required");
    return 0;
  }
  try {
    auto driver = std::make_shared<Driver>();
    if (!driver->open(config)) return 0;
    std::lock_guard<std::mutex> lock(drivers_mutex);
    while (drivers.count(next_handle)) {
      if (next_handle == LONG_MAX) next_handle = 1;
      else ++next_handle;
    }
    const long handle = next_handle;
    drivers.emplace(handle, std::move(driver));
    if (next_handle == LONG_MAX) next_handle = 1;
    else ++next_handle;
    return handle;
  } catch (const std::bad_alloc &) {
    syslog(LOG_ERR, "raweth: insufficient memory to open driver");
    return 0;
  }
}

extern "C" int VSCPClose(long handle)
{
  std::shared_ptr<Driver> driver;
  {
    std::lock_guard<std::mutex> lock(drivers_mutex);
    auto it = drivers.find(handle);
    if (it == drivers.end()) return VSCP_ERROR_INVALID_HANDLE;
    driver = it->second;
    drivers.erase(it);
  }
  driver->stop();
  return VSCP_ERROR_SUCCESS;
}

extern "C" int VSCPWrite(long handle, const vscpEvent *event, unsigned long)
{
  auto driver = get_driver(handle);
  return driver ? driver->write(event) : VSCP_ERROR_INVALID_HANDLE;
}

extern "C" int VSCPRead(long handle, vscpEvent *event, unsigned long timeout)
{
  auto driver = get_driver(handle);
  if (!driver) return VSCP_ERROR_INVALID_HANDLE;
  try {
    return driver->read(event, timeout);
  } catch (const std::bad_alloc &) {
    syslog(LOG_ERR, "raweth: insufficient memory to return event");
    return VSCP_ERROR_MEMORY;
  }
}

extern "C" unsigned long VSCPGetVersion()
{
  return 0x00020000UL;
}

extern "C" const char *VSCPGetVendorString()
{
  return "The VSCP Project, https://www.vscp.org";
}
