cmake_minimum_required(VERSION 3.20)
project(adb_standalone LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(ADB_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(VENDOR_DIR "" CACHE PATH "Path to extracted AOSP companion vendor directory")
set(ADB_PLATFORM_TOOLS_VERSION "37.0.1" CACHE STRING "Platform tools version string")
set(ADB_BUILD_NUMBER "github-actions" CACHE STRING "Build number string")

if(NOT VENDOR_DIR OR NOT EXISTS "${VENDOR_DIR}")
    message(FATAL_ERROR "VENDOR_DIR must point to the extracted AOSP companion vendor directory.")
endif()

add_compile_options(
    -Wno-attributes
    -Wno-ignored-attributes
    -Wno-deprecated-declarations
    -Wno-macro-redefined
)
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Wno-c++11-narrowing>)

# Generate version headers expected by AOSP adb
set(GENERATED_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/version.h.in"
    "${GENERATED_INCLUDE_DIR}/build/version.h"
    @ONLY
)
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/platform_tools_version.h.in"
    "${GENERATED_INCLUDE_DIR}/platform_tools_version.h"
    @ONLY
)

# System / MSYS2 dependencies
find_package(fmt CONFIG REQUIRED)
find_package(Protobuf CONFIG REQUIRED)
find_program(PROTOC_EXECUTABLE NAMES protoc REQUIRED)
find_package(ZLIB REQUIRED)
find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(libbrotlicommon REQUIRED IMPORTED_TARGET libbrotlicommon)
pkg_check_modules(libbrotlidec REQUIRED IMPORTED_TARGET libbrotlidec)
pkg_check_modules(libbrotlienc REQUIRED IMPORTED_TARGET libbrotlienc)
pkg_check_modules(liblz4 REQUIRED IMPORTED_TARGET liblz4)
pkg_check_modules(libzstd REQUIRED IMPORTED_TARGET libzstd)

# BoringSSL (provides crypto and ssl targets)
set(BUILD_TESTING OFF CACHE BOOL "Disable vendored tests" FORCE)
add_subdirectory("${VENDOR_DIR}/boringssl" "${CMAKE_CURRENT_BINARY_DIR}/boringssl" EXCLUDE_FROM_ALL)

# Bundled libusb
set(LIBUSB_SOURCES
    "${VENDOR_DIR}/libusb/libusb/core.c"
    "${VENDOR_DIR}/libusb/libusb/descriptor.c"
    "${VENDOR_DIR}/libusb/libusb/hotplug.c"
    "${VENDOR_DIR}/libusb/libusb/io.c"
    "${VENDOR_DIR}/libusb/libusb/sync.c"
    "${VENDOR_DIR}/libusb/libusb/strerror.c"
)
if(WIN32)
    list(APPEND LIBUSB_SOURCES
        "${VENDOR_DIR}/libusb/libusb/os/events_windows.c"
        "${VENDOR_DIR}/libusb/libusb/os/threads_windows.c"
        "${VENDOR_DIR}/libusb/libusb/os/windows_common.c"
        "${VENDOR_DIR}/libusb/libusb/os/windows_usbdk.c"
        "${VENDOR_DIR}/libusb/libusb/os/windows_winusb.c"
    )
endif()
add_library(adb_libusb STATIC ${LIBUSB_SOURCES})
target_include_directories(adb_libusb PRIVATE
    "${VENDOR_DIR}/libusb/libusb"
    "${VENDOR_DIR}/libusb/libusb/os"
    "${VENDOR_DIR}/libusb/windows"
)
target_include_directories(adb_libusb PUBLIC "${VENDOR_DIR}/libusb")

# AdbWinApi import library
if(WIN32)
    find_program(DLLTOOL_EXECUTABLE NAMES dlltool llvm-dlltool REQUIRED)
    set(ADBWINAPI_IMPORT_LIB "${CMAKE_CURRENT_BINARY_DIR}/libAdbWinApi.dll.a")
    add_custom_command(
        OUTPUT "${ADBWINAPI_IMPORT_LIB}"
        COMMAND "${DLLTOOL_EXECUTABLE}" -d "${CMAKE_CURRENT_SOURCE_DIR}/AdbWinApi.def" -l "${ADBWINAPI_IMPORT_LIB}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/AdbWinApi.def"
        COMMENT "Generating AdbWinApi import library"
    )
    add_custom_target(adbwinapi_implib DEPENDS "${ADBWINAPI_IMPORT_LIB}")
endif()

# liblog
add_library(liblog STATIC
    "${VENDOR_DIR}/logging/liblog/log_event_list.cpp"
    "${VENDOR_DIR}/logging/liblog/log_event_write.cpp"
    "${VENDOR_DIR}/logging/liblog/logger_name.cpp"
    "${VENDOR_DIR}/logging/liblog/logger_read.cpp"
    "${VENDOR_DIR}/logging/liblog/logger_write.cpp"
    "${VENDOR_DIR}/logging/liblog/properties.cpp"
    "${VENDOR_DIR}/logging/liblog/logprint.cpp"
)
target_compile_definitions(liblog PRIVATE
    LIBLOG_LOG_TAG=1006
    _XOPEN_SOURCE=700
    FAKE_LOG_DEVICE=1
    $<$<BOOL:${WIN32}>:WIN32_LEAN_AND_MEAN>
)
target_include_directories(liblog PUBLIC
    "${VENDOR_DIR}/core/include"
    "${VENDOR_DIR}/logging/liblog/include"
    "${VENDOR_DIR}/core/libcutils/include"
    "${VENDOR_DIR}/libbase/include"
)

# libbase
set(LIBBASE_SOURCES
    "${VENDOR_DIR}/libbase/chrono_utils.cpp"
    "${VENDOR_DIR}/libbase/file.cpp"
    "${VENDOR_DIR}/libbase/hex.cpp"
    "${VENDOR_DIR}/libbase/logging.cpp"
    "${VENDOR_DIR}/libbase/mapped_file.cpp"
    "${VENDOR_DIR}/libbase/parsebool.cpp"
    "${VENDOR_DIR}/libbase/parsenetaddress.cpp"
    "${VENDOR_DIR}/libbase/posix_strerror_r.cpp"
    "${VENDOR_DIR}/libbase/process.cpp"
    "${VENDOR_DIR}/libbase/properties.cpp"
    "${VENDOR_DIR}/libbase/result.cpp"
    "${VENDOR_DIR}/libbase/stringprintf.cpp"
    "${VENDOR_DIR}/libbase/strings.cpp"
    "${VENDOR_DIR}/libbase/threads.cpp"
)
if(WIN32)
    list(APPEND LIBBASE_SOURCES
        "${VENDOR_DIR}/libbase/errors_windows.cpp"
        "${VENDOR_DIR}/libbase/utf8.cpp"
    )
else()
    list(APPEND LIBBASE_SOURCES
        "${VENDOR_DIR}/libbase/cmsg.cpp"
        "${VENDOR_DIR}/libbase/errors_unix.cpp"
    )
endif()
add_library(libbase STATIC ${LIBBASE_SOURCES})
if(WIN32)
    target_compile_definitions(libbase PUBLIC _POSIX_C_SOURCE)
endif()
target_include_directories(libbase PUBLIC
    "${VENDOR_DIR}/libbase/include"
    "${VENDOR_DIR}/core/include"
)
target_link_libraries(libbase PUBLIC fmt::fmt liblog)

# libcutils
set(LIBCUTILS_SOURCES
    "${VENDOR_DIR}/core/libcutils/config_utils.cpp"
    "${VENDOR_DIR}/core/libcutils/iosched_policy.cpp"
    "${VENDOR_DIR}/core/libcutils/load_file.cpp"
    "${VENDOR_DIR}/core/libcutils/native_handle.cpp"
    "${VENDOR_DIR}/core/libcutils/properties.cpp"
    "${VENDOR_DIR}/core/libcutils/record_stream.cpp"
    "${VENDOR_DIR}/core/libcutils/sockets.cpp"
    "${VENDOR_DIR}/core/libcutils/strlcpy.c"
)
if(WIN32)
    list(APPEND LIBCUTILS_SOURCES
        "${VENDOR_DIR}/core/libcutils/socket_inaddr_any_server_windows.cpp"
        "${VENDOR_DIR}/core/libcutils/socket_network_client_windows.cpp"
        "${VENDOR_DIR}/core/libcutils/sockets_windows.cpp"
    )
endif()
add_library(libcutils STATIC ${LIBCUTILS_SOURCES})
target_compile_definitions(libcutils PRIVATE _GNU_SOURCE)
target_include_directories(libcutils PRIVATE
    "${VENDOR_DIR}/logging/liblog/include"
    "${VENDOR_DIR}/core/libutils/include"
)
target_include_directories(libcutils PUBLIC
    "${VENDOR_DIR}/core/libcutils/include"
    "${VENDOR_DIR}/libbase/include"
)

# libdiagnoseusb
add_library(libdiagnoseusb STATIC
    "${VENDOR_DIR}/core/diagnose_usb/diagnose_usb.cpp"
)
target_include_directories(libdiagnoseusb PUBLIC
    "${VENDOR_DIR}/core/diagnose_usb/include"
    "${VENDOR_DIR}/core/include"
    "${VENDOR_DIR}/libbase/include"
)

# libcrypto_utils
add_library(libcrypto_utils STATIC
    "${VENDOR_DIR}/core/libcrypto_utils/android_pubkey.cpp"
)
target_include_directories(libcrypto_utils PUBLIC
    "${VENDOR_DIR}/core/libcrypto_utils/include"
    "${VENDOR_DIR}/boringssl/include"
)

# libziparchive
add_library(libzip STATIC
    "${VENDOR_DIR}/libziparchive/zip_archive.cc"
    "${VENDOR_DIR}/libziparchive/zip_archive_stream_entry.cc"
    "${VENDOR_DIR}/libziparchive/zip_cd_entry_map.cc"
    "${VENDOR_DIR}/libziparchive/zip_error.cpp"
    "${VENDOR_DIR}/libziparchive/zip_writer.cc"
)
target_compile_definitions(libzip PRIVATE ZLIB_CONST)
target_include_directories(libzip PUBLIC
    "${VENDOR_DIR}/libziparchive/include"
    "${VENDOR_DIR}/libziparchive/incfs_support/include"
    "${VENDOR_DIR}/core/include"
    "${VENDOR_DIR}/logging/liblog/include"
    "${VENDOR_DIR}/libbase/include"
)
target_link_libraries(libzip PUBLIC ZLIB::ZLIB libbase)

# libutil (needed by Android 17 adbusb/Unicode utilities)
add_library(libutil STATIC
    "${VENDOR_DIR}/core/libutils/binder/Unicode.cpp"
    "${VENDOR_DIR}/core/libutils/FileMap.cpp"
)
target_include_directories(libutil PUBLIC
    "${VENDOR_DIR}/core/include"
    "${VENDOR_DIR}/core/libutils/include"
    "${VENDOR_DIR}/logging/liblog/include"
    "${VENDOR_DIR}/libbase/include"
)
target_link_libraries(libutil PUBLIC liblog)

# Protobuf generation
set(PROTO_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/proto_gen")
file(MAKE_DIRECTORY "${PROTO_GEN_DIR}")

function(adb_generate_proto PROTO_FILE PROTO_IMPORT_ROOT OUTPUT_SUBDIR OUT_SRCS OUT_HDRS)
    get_filename_component(PROTO_NAME "${PROTO_FILE}" NAME_WE)
    if(OUTPUT_SUBDIR)
        set(OUT_BASE "${PROTO_GEN_DIR}/${OUTPUT_SUBDIR}/${PROTO_NAME}")
    else()
        set(OUT_BASE "${PROTO_GEN_DIR}/${PROTO_NAME}")
    endif()
    set(GEN_CC "${OUT_BASE}.pb.cc")
    set(GEN_H "${OUT_BASE}.pb.h")
    add_custom_command(
        OUTPUT "${GEN_CC}" "${GEN_H}"
        COMMAND "${PROTOC_EXECUTABLE}"
            --cpp_out="${PROTO_GEN_DIR}"
            -I "${PROTO_IMPORT_ROOT}"
            "${PROTO_FILE}"
        DEPENDS "${PROTO_FILE}"
        COMMENT "Generating protobuf C++ sources for ${PROTO_FILE}"
    )
    list(APPEND ${OUT_SRCS} "${GEN_CC}")
    list(APPEND ${OUT_HDRS} "${GEN_H}")
    set(${OUT_SRCS} "${${OUT_SRCS}}" PARENT_SCOPE)
    set(${OUT_HDRS} "${${OUT_HDRS}}" PARENT_SCOPE)
endfunction()

set(ADB_PROTO_SRCS "")
set(ADB_PROTO_HDRS "")
foreach(proto_name adb_host adb_known_hosts app_processes key_type pairing)
    adb_generate_proto(
        "${ADB_SOURCE_DIR}/proto/${proto_name}.proto"
        "${ADB_SOURCE_DIR}/proto"
        ""
        ADB_PROTO_SRCS
        ADB_PROTO_HDRS
    )
endforeach()
adb_generate_proto(
    "${ADB_SOURCE_DIR}/fastdeploy/proto/ApkEntry.proto"
    "${ADB_SOURCE_DIR}"
    "fastdeploy/proto"
    ADB_PROTO_SRCS
    ADB_PROTO_HDRS
)

add_library(libadb_protos STATIC ${ADB_PROTO_SRCS} ${ADB_PROTO_HDRS})
target_include_directories(libadb_protos PUBLIC "${PROTO_GEN_DIR}")
target_link_libraries(libadb_protos PUBLIC protobuf::libprotobuf)

# libadb_sysdeps
add_library(libadb_sysdeps STATIC
    "${ADB_SOURCE_DIR}/sysdeps/env.cpp"
)
target_include_directories(libadb_sysdeps PUBLIC
    "${ADB_SOURCE_DIR}"
    "${VENDOR_DIR}/libbase/include"
)
target_link_libraries(libadb_sysdeps PUBLIC libbase)

# adb crypto, tls, pairing libraries from this repository
add_library(libadb_crypto STATIC
    "${ADB_SOURCE_DIR}/crypto/key.cpp"
    "${ADB_SOURCE_DIR}/crypto/rsa_2048_key.cpp"
    "${ADB_SOURCE_DIR}/crypto/x509_generator.cpp"
    ${ADB_PROTO_HDRS}
)
target_include_directories(libadb_crypto PUBLIC
    "${ADB_SOURCE_DIR}"
    "${ADB_SOURCE_DIR}/crypto/include"
    "${PROTO_GEN_DIR}"
    "${VENDOR_DIR}/boringssl/include"
    "${VENDOR_DIR}/core/libcrypto_utils/include"
    "${VENDOR_DIR}/libbase/include"
)
target_link_libraries(libadb_crypto PUBLIC libadb_protos libadb_sysdeps libbase crypto)

add_library(libadb_tls STATIC
    "${ADB_SOURCE_DIR}/tls/adb_ca_list.cpp"
    "${ADB_SOURCE_DIR}/tls/tls_connection.cpp"
)
target_include_directories(libadb_tls PUBLIC
    "${ADB_SOURCE_DIR}"
    "${ADB_SOURCE_DIR}/tls/include"
    "${VENDOR_DIR}/boringssl/include"
    "${VENDOR_DIR}/libbase/include"
)
target_link_libraries(libadb_tls PUBLIC libbase crypto ssl)

add_library(libadb_pairing STATIC
    "${ADB_SOURCE_DIR}/pairing_auth/aes_128_gcm.cpp"
    "${ADB_SOURCE_DIR}/pairing_auth/pairing_auth.cpp"
    "${ADB_SOURCE_DIR}/pairing_connection/pairing_connection.cpp"
    ${ADB_PROTO_HDRS}
)
target_compile_definitions(libadb_pairing PUBLIC ADB_HOST=1)
target_include_directories(libadb_pairing PUBLIC
    "${ADB_SOURCE_DIR}"
    "${ADB_SOURCE_DIR}/pairing_auth/include"
    "${ADB_SOURCE_DIR}/pairing_connection/include"
    "${ADB_SOURCE_DIR}/tls/include"
    "${PROTO_GEN_DIR}"
    "${VENDOR_DIR}/boringssl/include"
    "${VENDOR_DIR}/libbase/include"
)
target_link_libraries(libadb_pairing PUBLIC libadb_protos libadb_tls libbase crypto ssl)

# adb executable compiled directly from this repository's source
set(ADB_SOURCES
    "${ADB_SOURCE_DIR}/adb.cpp"
    "${ADB_SOURCE_DIR}/adb_io.cpp"
    "${ADB_SOURCE_DIR}/adb_listeners.cpp"
    "${ADB_SOURCE_DIR}/adb_mdns.cpp"
    "${ADB_SOURCE_DIR}/adb_trace.cpp"
    "${ADB_SOURCE_DIR}/adb_unique_fd.cpp"
    "${ADB_SOURCE_DIR}/adb_utils.cpp"
    "${ADB_SOURCE_DIR}/apacket_reader.cpp"
    "${ADB_SOURCE_DIR}/fdevent/fdevent.cpp"
    "${ADB_SOURCE_DIR}/fdevent/fdevent_poll.cpp"
    "${ADB_SOURCE_DIR}/services.cpp"
    "${ADB_SOURCE_DIR}/shell_service_protocol.cpp"
    "${ADB_SOURCE_DIR}/sockets.cpp"
    "${ADB_SOURCE_DIR}/socket_spec.cpp"
    "${ADB_SOURCE_DIR}/sysdeps/errno.cpp"
    "${ADB_SOURCE_DIR}/transport.cpp"
    "${ADB_SOURCE_DIR}/transport_fd.cpp"
    "${ADB_SOURCE_DIR}/types.cpp"
    "${ADB_SOURCE_DIR}/client/adb_client.cpp"
    "${ADB_SOURCE_DIR}/client/adb_install.cpp"
    "${ADB_SOURCE_DIR}/client/adb_wifi.cpp"
    "${ADB_SOURCE_DIR}/client/adbusb/adb_usb_connection.cpp"
    "${ADB_SOURCE_DIR}/client/adbusb/adb_usb_descriptors.cpp"
    "${ADB_SOURCE_DIR}/client/auth.cpp"
    "${ADB_SOURCE_DIR}/client/blame_kill.cpp"
    "${ADB_SOURCE_DIR}/client/bugreport.cpp"
    "${ADB_SOURCE_DIR}/client/commandline.cpp"
    "${ADB_SOURCE_DIR}/client/console.cpp"
    "${ADB_SOURCE_DIR}/client/detach.cpp"
    "${ADB_SOURCE_DIR}/client/discovered_services.cpp"
    "${ADB_SOURCE_DIR}/client/file_sync_client.cpp"
    "${ADB_SOURCE_DIR}/client/incremental.cpp"
    "${ADB_SOURCE_DIR}/client/incremental_server.cpp"
    "${ADB_SOURCE_DIR}/client/incremental_utils.cpp"
    "${ADB_SOURCE_DIR}/client/line_printer.cpp"
    "${ADB_SOURCE_DIR}/client/main.cpp"
    "${ADB_SOURCE_DIR}/client/mdns_tracker.cpp"
    "${ADB_SOURCE_DIR}/client/mdns_utils.cpp"
    "${ADB_SOURCE_DIR}/client/pairing/pairing_client.cpp"
    "${ADB_SOURCE_DIR}/client/transport_emulator.cpp"
    "${ADB_SOURCE_DIR}/client/transport_mdns.cpp"
    "${ADB_SOURCE_DIR}/client/transport_usb.cpp"
    "${ADB_SOURCE_DIR}/client/usb_libusb.cpp"
    "${ADB_SOURCE_DIR}/client/usb_libusb_device.cpp"
    "${ADB_SOURCE_DIR}/client/usb_libusb_hotplug.cpp"
    "${ADB_SOURCE_DIR}/client/usb_libusb_inhouse_hotplug.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/stubs/mdns_stub.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/stubs/fastdeploy_stub.cpp"
    ${ADB_PROTO_HDRS}
)

if(WIN32)
    list(APPEND ADB_SOURCES
        "${ADB_SOURCE_DIR}/client/adbusb/windows.cpp"
        "${ADB_SOURCE_DIR}/client/usb_windows.cpp"
        "${ADB_SOURCE_DIR}/sysdeps_win32.cpp"
        "${ADB_SOURCE_DIR}/sysdeps/win32/errno.cpp"
        "${ADB_SOURCE_DIR}/sysdeps/win32/stat.cpp"
    )
endif()

add_executable(adb ${ADB_SOURCES})

target_compile_options(adb PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-include>
    $<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/compat/adb_preinclude.h>
)

target_compile_definitions(adb PRIVATE
    ADB_HOST=1
    ANDROID_BASE_UNIQUE_FD_DISABLE_IMPLICIT_CONVERSION=1
    _GNU_SOURCE
)
if(WIN32)
    target_compile_definitions(adb PRIVATE
        UNICODE=1
        _UNICODE=1
        _POSIX
        _POSIX_SOURCE
    )
endif()

target_include_directories(adb PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/compat"
    "${GENERATED_INCLUDE_DIR}"
    "${PROTO_GEN_DIR}"
    "${ADB_SOURCE_DIR}"
    "${ADB_SOURCE_DIR}/crypto/include"
    "${ADB_SOURCE_DIR}/pairing_auth/include"
    "${ADB_SOURCE_DIR}/pairing_connection/include"
    "${ADB_SOURCE_DIR}/tls/include"
    "${VENDOR_DIR}/boringssl/include"
    "${VENDOR_DIR}/core/include"
    "${VENDOR_DIR}/core/libcrypto_utils/include"
    "${VENDOR_DIR}/core/libcutils/include"
    "${VENDOR_DIR}/core/libutils/include"
    "${VENDOR_DIR}/core/diagnose_usb/include"
    "${VENDOR_DIR}/libbase/include"
    "${VENDOR_DIR}/libziparchive/include"
    "${VENDOR_DIR}/libusb"
    "${VENDOR_DIR}/logging/liblog/include"
    $<$<BOOL:${WIN32}>:${VENDOR_DIR}/development/host/windows/usb/api>
)

target_link_libraries(adb PRIVATE
    libadb_crypto
    libadb_sysdeps
    libadb_tls
    libadb_pairing
    libadb_protos
    libbase
    libcrypto_utils
    libcutils
    libdiagnoseusb
    liblog
    libutil
    libzip
    adb_libusb
    crypto
    ssl
    fmt::fmt
    protobuf::libprotobuf
    PkgConfig::libbrotlicommon
    PkgConfig::libbrotlidec
    PkgConfig::libbrotlienc
    PkgConfig::liblz4
    PkgConfig::libzstd
    ZLIB::ZLIB
    Threads::Threads
)

if(WIN32)
    add_dependencies(adb adbwinapi_implib)
    target_link_libraries(adb PRIVATE
        "${ADBWINAPI_IMPORT_LIB}"
        advapi32
        bcrypt
        cfgmgr32
        gdi32
        iphlpapi
        ole32
        setupapi
        user32
        userenv
        winusb
        ws2_32
    )
    target_link_options(adb PRIVATE -municode)
endif()
