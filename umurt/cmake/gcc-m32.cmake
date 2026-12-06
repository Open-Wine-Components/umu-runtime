set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR i686)

set(DEB_HOST_GNU_TYPE i686-linux-gnu)
set(gcc_suffix "")

set(CMAKE_C_COMPILER gcc${gcc_suffix})
set(CMAKE_CXX_COMPILER g++${gcc_suffix})
set(PKG_CONFIG_EXECUTABLE ${DEB_HOST_GNU_TYPE}-pkgconf)
set(CMAKE_C_FLAGS_INIT -m32)
set(CMAKE_CXX_FLAGS_INIT -m32)
