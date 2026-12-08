#include <vscp.h>

#include <cstdio>

extern "C" long VSCPOpen(const char *, const unsigned char *);
extern "C" int VSCPClose(long);
extern "C" int VSCPWrite(long, const vscpEvent *, unsigned long);
extern "C" int VSCPRead(long, vscpEvent *, unsigned long);

int main()
{
  const unsigned char guid[16] = {};
  vscpEvent event = {};
  if (VSCPOpen(nullptr, guid) != 0 ||
      VSCPOpen("{bad json}", guid) != 0 ||
      VSCPOpen("{\"localmac\":\"invalid\"}", guid) != 0 ||
      VSCPOpen("{\"localmac\":\"02:00:00:00:00:01\",\"subaddr\":65536}", guid) != 0 ||
      VSCPOpen("{\"localmac\":\"02:00:00:00:00:01\",\"filter\":\"invalid\"}", guid) != 0 ||
      VSCPOpen("{}", nullptr) != 0 ||
      VSCPClose(-1) != VSCP_ERROR_INVALID_HANDLE ||
      VSCPRead(-1, &event, 0) != VSCP_ERROR_INVALID_HANDLE ||
      VSCPWrite(-1, &event, 0) != VSCP_ERROR_INVALID_HANDLE) {
    std::fprintf(stderr, "Driver ABI error handling failed\n");
    return 1;
  }
  return 0;
}
