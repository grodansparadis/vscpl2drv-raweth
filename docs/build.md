# Build files and requirements

The repository contains the Linux implementation under `linux/` and Windows
project files under `win32/`. The Linux driver uses libpcap; on Debian or Ubuntu
install its development package with:

```bash
sudo apt install libpcap-dev
```

The Linux build files are
[`linux/Makefile`](https://github.com/grodansparadis/vscpl2drv-raweth/blob/master/linux/Makefile)
and
[`linux/Makefile.in`](https://github.com/grodansparadis/vscpl2drv-raweth/blob/master/linux/Makefile.in).
The project also uses source from the
[`vscp` submodule](https://github.com/grodansparadis/vscp).

For the original driver usage and build notes, see the
[legacy documentation](http://www.vscp.org/docs/vscpd/doku.php?id=level2_driver_raw_ethernet).
