# Configuration

The current Level II driver accepts a JSON configuration file path or a JSON
object string as its `VSCPOpen` configuration parameter. For example:

```json
{
  "interface": "eth0",
  "localmac": "00:26:55:CA:1F:DA",
  "subaddr": 0,
  "filter": "0,0,0,-",
  "mask": "0,0,0,-"
}
```

| Option | Meaning | Default |
| --- | --- | --- |
| `interface` | Ethernet interface name | `eth0` |
| `localmac` | Source MAC address in six colon-separated hexadecimal bytes | MAC address of the interface |
| `subaddr` | Source subaddress, an integer from 0 to 65535 | `0` |
| `filter` | VSCP receive filter: `priority,class,type,GUID` | All zeroes |
| `mask` | VSCP receive mask: `priority,class,type,GUID` | All zeroes (accept all events) |

Filter and mask numbers may be decimal or prefixed with `0x`. Use `-` for an
all-zero GUID, or specify all 16 GUID bytes separated by colons. See the
[VSCP specification](https://grodansparadis.github.io/vscp-doc-spec/#/) for
filter semantics.

The process running the driver needs permission to capture and send raw
Ethernet frames. On Linux this generally requires `CAP_NET_RAW`; promiscuous
capture may also require `CAP_NET_ADMIN`. On macOS, the process needs access to
the relevant `/dev/bpf` device. Errors are reported to syslog.

The modern driver uses the current Level II API and JSON configuration.
The semicolon-separated configuration string and server variables used by the
legacy driver are not supported by this implementation.
