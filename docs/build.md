# Build the driver

CI is configured to build the current driver on Linux x86-64, Raspberry Pi
OS (32-bit ARMv6 and 64-bit ARM), and macOS (Intel and Apple silicon), and
upload the shared library for each architecture as a workflow artifact, with
a Debian package (amd64, arm64, armhf) for Linux. A version tag makes a
release with them, and the packages are in the VSCP apt repository
(https://apt.vscp.org): `sudo apt install vscpl2drv-raweth`.

On Debian or Raspberry Pi OS, install the build dependencies:

```bash
sudo apt install build-essential cmake pkg-config libpcap-dev libexpat1-dev \
  libssl-dev nlohmann-json3-dev
```

(With `libspdlog-dev` installed the system spdlog is used, and the driver
then also needs that release's fmt library; without it CMake fetches spdlog.)

Build and test:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

The first configure downloads the VSCP source archive at commit
`d75d4f5c6c097a1dca841b63727c79c522b701ce` via CMake FetchContent and verifies
its SHA-256 hash. For an offline build, supply an already populated copy of
that commit with `-DFETCHCONTENT_SOURCE_DIR_VSCP=/path/to/vscp`.

The output is `build/libvscpl2drv-raweth.so`. `cd build && cpack -G DEB`
makes a Debian package that installs it in `/var/lib/vscp/drivers/level2/`. A separate loopback integration
test, `build/raweth-live-test`, requires `CAP_NET_RAW`. Run it in an isolated
network environment. CI runs this test on native Linux and ARM64; the ARMv6
job runs under QEMU user-mode emulation, which may not support libpcap's
capture ioctls.

On macOS, install the dependencies with Homebrew:

```bash
brew install cmake pkgconf libpcap openssl@3 expat spdlog nlohmann-json
export PKG_CONFIG_PATH="$(brew --prefix libpcap)/lib/pkgconfig"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix)" \
  -DOPENSSL_ROOT_DIR="$(brew --prefix openssl@3)"
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

The output is `build/libvscpl2drv-raweth.dylib`. Its linked Homebrew libraries
must also be available on the target machine. Raw capture requires access to
the appropriate `/dev/bpf` devices.

The [legacy Linux build files](https://github.com/grodansparadis/vscpl2drv-raweth/tree/master/linux)
and [Windows project files](https://github.com/grodansparadis/vscpl2drv-raweth/tree/master/win32)
target an older VSCP interface and are not used by this build.
The current driver does not yet support Windows.
