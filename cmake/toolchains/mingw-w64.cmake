set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++)
set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)

get_filename_component(_toolchain_dir "${CMAKE_CURRENT_LIST_FILE}" PATH)
get_filename_component(_project_root "${_toolchain_dir}/../.." ABSOLUTE)
set(_default_msys "${_project_root}/msys-root/mingw64")

set(MSYS2_MINGW64 "${MSYS2_MINGW64}" CACHE PATH "Path to the extracted MSYS2 mingw64 root")
if(NOT MSYS2_MINGW64)
    set(MSYS2_MINGW64 "${_default_msys}" CACHE PATH "Path to the extracted MSYS2 mingw64 root" FORCE)
endif()

if(NOT EXISTS "${MSYS2_MINGW64}")
    message(FATAL_ERROR "MSYS2 mingw64 root not found at '${MSYS2_MINGW64}'. Set MSYS2_MINGW64 to the extracted path.")
endif()

set(CMAKE_FIND_ROOT_PATH "${MSYS2_MINGW64}")
set(CMAKE_SYSROOT "${MSYS2_MINGW64}")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

list(APPEND CMAKE_PREFIX_PATH "${MSYS2_MINGW64}")
