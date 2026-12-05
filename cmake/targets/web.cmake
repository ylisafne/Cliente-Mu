# Web (Emscripten / WebAssembly).
# What a target file sets is described in docs/build/README.md (Targets).
#
# The browser has no TCP sockets and cannot load the NativeAOT network library: the network exports come from the
# target's own adapter (Dotnet/SymbolSources/WebSymbolSource.cpp). Crypto++ and libjpeg-turbo have no Emscripten
# packages, so this file builds both from source and defines MuDep::Cryptopp and MuDep::TurboJPEG itself.

include(FetchContent)

set(MU_PLATFORM_SOURCES "posix")
set(MU_TARGET_ADAPTERS
  "Core/Platform/Adapters/UserFolderSdl.cpp"
  "Core/Platform/Adapters/UserFilesOnDisk.cpp"
  "Core/Platform/Adapters/CredentialsUnavailable.cpp"
  "GameShop/FileDownloader/Adapters/ShopDownloadUnavailable.cpp"
  "Core/Utilities/Adapters/CpuUsageUnavailable.cpp"
  "Render/Renderer/Adapters/GpuDeviceSdlChoice.cpp"
  "Core/Utilities/Log/Adapters/LogSinksNone.cpp")
set(MU_TARGET_DEPENDENCIES Cryptopp TurboJPEG)
set(MU_TARGET_SYSTEM_LIBRARIES "")

set(MU_MANAGED_SYMBOL_SOURCE "web")
set(MU_TARGET_SYMBOL_ADAPTER "${CMAKE_CURRENT_SOURCE_DIR}/source/Dotnet/SymbolSources/WebSymbolSource.cpp")

# --- libjpeg-turbo (TurboJPEG API), static, without SIMD -------------------------------------------------------------
# libjpeg-turbo refuses add_subdirectory(), so it builds as an external project with the same toolchain.
if(NOT TARGET MuDep::TurboJPEG)
  include(ExternalProject)
  set(_mu_jpeg_prefix "${CMAKE_BINARY_DIR}/_deps/libjpeg_turbo")
  set(_mu_jpeg_library "${_mu_jpeg_prefix}/lib/libturbojpeg.a")
  ExternalProject_Add(mu_libjpeg_turbo
    URL https://github.com/libjpeg-turbo/libjpeg-turbo/releases/download/3.1.2/libjpeg-turbo-3.1.2.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE
    PREFIX "${_mu_jpeg_prefix}"
    CMAKE_ARGS
      "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}"
      "-DCMAKE_INSTALL_PREFIX=${_mu_jpeg_prefix}"
      -DCMAKE_INSTALL_LIBDIR=lib
      -DCMAKE_BUILD_TYPE=Release
      -DENABLE_SHARED=OFF -DENABLE_STATIC=ON -DWITH_SIMD=OFF -DWITH_TURBOJPEG=ON
      -DWITH_TOOLS=OFF -DWITH_TESTS=OFF
    BUILD_BYPRODUCTS "${_mu_jpeg_library}")
  file(MAKE_DIRECTORY "${_mu_jpeg_prefix}/include")
  add_library(mu_turbojpeg_static STATIC IMPORTED GLOBAL)
  set_target_properties(mu_turbojpeg_static PROPERTIES
    IMPORTED_LOCATION "${_mu_jpeg_library}"
    INTERFACE_INCLUDE_DIRECTORIES "${_mu_jpeg_prefix}/include")
  add_dependencies(mu_turbojpeg_static mu_libjpeg_turbo)
  add_library(MuDep_TurboJPEG INTERFACE)
  add_library(MuDep::TurboJPEG ALIAS MuDep_TurboJPEG)
  target_link_libraries(MuDep_TurboJPEG INTERFACE mu_turbojpeg_static)
endif()

# --- Crypto++ (through cryptopp-cmake), static, without assembly -----------------------------------------------------
if(NOT TARGET MuDep::Cryptopp)
  FetchContent_Declare(cryptopp_cmake
    URL https://github.com/abdes/cryptopp-cmake/archive/refs/tags/CRYPTOPP_8_9_0.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE)
  set(CRYPTOPP_BUILD_TESTING OFF CACHE BOOL "" FORCE)
  set(CRYPTOPP_INSTALL OFF CACHE BOOL "" FORCE)
  set(CRYPTOPP_DISABLE_ASM ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(cryptopp_cmake)
  add_library(MuDep_Cryptopp INTERFACE)
  add_library(MuDep::Cryptopp ALIAS MuDep_Cryptopp)
  target_link_libraries(MuDep_Cryptopp INTERFACE cryptopp::cryptopp)
endif()
