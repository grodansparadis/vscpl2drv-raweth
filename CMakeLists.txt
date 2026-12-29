cmake_minimum_required(VERSION 3.16)
# The driver's version, also the version of its packages and releases
project(vscpl2drv-raweth VERSION 1.2.0 LANGUAGES C CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT APPLE)
  message(FATAL_ERROR "The raw Ethernet driver currently supports Linux and macOS only")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include(FetchContent)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
FetchContent_Declare(vscp
  URL https://codeload.github.com/grodansparadis/vscp/tar.gz/b77097bc44cb4b210497d453f82ad177edae2f62
  URL_HASH SHA256=c01641ab0b1507a8631e4251d1d88369169508de71dc08311d5e6dd86d3d7b02
  SOURCE_SUBDIR .raweth-source-only)
if(CMAKE_VERSION VERSION_LESS 3.18)
  FetchContent_GetProperties(vscp)
  if(NOT vscp_POPULATED)
    FetchContent_Populate(vscp)
  endif()
else()
  FetchContent_MakeAvailable(vscp)
endif()
set(VSCP_SOURCE_DIR "${vscp_SOURCE_DIR}")

find_package(Threads REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(EXPAT REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PCAP REQUIRED IMPORTED_TARGET libpcap)
find_package(nlohmann_json 3.2 REQUIRED)

find_package(spdlog CONFIG QUIET)
if(NOT spdlog_FOUND)
  FetchContent_Declare(spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG v1.17.0
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(spdlog)
endif()

add_library(vscp-common STATIC
  "${VSCP_SOURCE_DIR}/src/vscp/common/guid.cpp"
  "${VSCP_SOURCE_DIR}/src/vscp/common/vscpdatetime.cpp"
  "${VSCP_SOURCE_DIR}/src/vscp/common/vscphelper.cpp"
  "${VSCP_SOURCE_DIR}/src/common/vscphelper-common.cpp"
  "${VSCP_SOURCE_DIR}/src/common/vscpbase64.c"
  "${VSCP_SOURCE_DIR}/src/common/vscp-aes.c"
  "${VSCP_SOURCE_DIR}/src/common/crc.c"
  "${VSCP_SOURCE_DIR}/src/common/crc8.c"
  "${VSCP_SOURCE_DIR}/src/common/vscpmd5.c")
target_include_directories(vscp-common PUBLIC
  "${VSCP_SOURCE_DIR}/src/vscp/common" "${VSCP_SOURCE_DIR}/src/common")
target_compile_definitions(vscp-common PUBLIC VSCP_DISABLE_HELPER_LOGGING)
target_link_libraries(vscp-common PUBLIC
  spdlog::spdlog_header_only nlohmann_json::nlohmann_json OpenSSL::Crypto EXPAT::EXPAT)

add_library(vscpl2drv-raweth SHARED src/raweth.cpp)
target_link_libraries(vscpl2drv-raweth PRIVATE vscp-common PkgConfig::PCAP Threads::Threads)
if(APPLE)
  target_link_options(vscpl2drv-raweth PRIVATE "LINKER:-undefined,error")
else()
  target_link_options(vscpl2drv-raweth PRIVATE "LINKER:--no-undefined")
endif()

include(CTest)
if(BUILD_TESTING)
  add_executable(raweth-frame-test tests/frame-test.cpp)
  target_link_libraries(raweth-frame-test PRIVATE vscp-common)
  add_test(NAME raweth-frame-test COMMAND raweth-frame-test)
  add_executable(raweth-abi-test tests/abi-test.cpp)
  target_include_directories(raweth-abi-test PRIVATE "${VSCP_SOURCE_DIR}/src/vscp/common")
  target_link_libraries(raweth-abi-test PRIVATE vscpl2drv-raweth)
  add_test(NAME raweth-abi-test COMMAND raweth-abi-test)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(raweth-live-test tests/live-test.cpp)
    target_include_directories(raweth-live-test PRIVATE "${VSCP_SOURCE_DIR}/src/vscp/common")
    target_link_libraries(raweth-live-test PRIVATE vscpl2drv-raweth PkgConfig::PCAP)
  endif()
endif()

# --- Install and packages (Linux) -------------------------------------------

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX /usr CACHE PATH "Install prefix" FORCE)
  endif()
  include(GNUInstallDirs)
  # Where the VSCP daemons look for Level II drivers
  install(TARGETS vscpl2drv-raweth LIBRARY DESTINATION /var/lib/vscp/drivers/level2)
  install(FILES README.md LICENSE README_CHANGES.md docs/configuration.md docs/build.md
          DESTINATION ${CMAKE_INSTALL_DOCDIR})

  set(CPACK_PACKAGE_NAME vscpl2drv-raweth)
  set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
  set(CPACK_PACKAGE_VENDOR "the VSCP Project")
  set(CPACK_PACKAGE_CONTACT "akhe@vscp.org")
  set(CPACK_PACKAGE_DESCRIPTION_SUMMARY
      "VSCP Level II driver that sends and receives VSCP events as raw Ethernet frames")
  set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/LICENSE")
  set(CPACK_GENERATOR "DEB")
  set(CPACK_SET_DESTDIR ON)
  set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
  # Every build is native (also the Raspberry Pi ones), so dpkg-shlibdeps
  # finds the libraries the driver needs (libpcap, OpenSSL, expat)
  set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
  set(CPACK_DEBIAN_PACKAGE_SECTION "net")
  set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
  include(CPack)
endif()
