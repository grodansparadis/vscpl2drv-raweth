# Configuration

The driver selects a network interface and can optionally use a local source
MAC address. The `VSCPOpen` configuration parameter accepts semicolon-separated
values in this order:

```text
interface;localmac
```

For example:

```text
eth0;00:26:55:CA:1F:DA
```

The interface defaults to `eth0` when it is not supplied. The local MAC address
is optional.

The driver also reads settings from the VSCP server using the configured
variable prefix:

| Variable suffix | Meaning |
| --- | --- |
| `_interface` | Ethernet interface name |
| `_localmac` | Local source MAC address |
| `_filter` | VSCP event filter |
| `_mask` | VSCP event mask |
| `_subaddr` | Driver subaddress |
| `_setup` | XML setup containing `interface`, `localmac`, `subaddr`, `filter`, and `mask` attributes |

Filter and mask values use the standard VSCP format. See the
[VSCP specification](https://grodansparadis.github.io/vscp-doc-spec/#/) for
details.
