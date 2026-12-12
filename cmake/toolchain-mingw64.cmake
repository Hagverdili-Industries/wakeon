# CMake Toolchain file for cross-compiling WakeOn from Linux to 64-bit Windows (MinGW-w64)

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

# Match Qt 6 official win64_mingw toolchain ABI (x86_64-w64-mingw32 POSIX threads + SEH + msvcrt),
# with fallback if only UCRT triplet is installed.
if(NOT DEFINED MINGW_TRIPLET)
    find_program(_POSIX_GPP NAMES x86_64-w64-mingw32-g++-posix x86_64-w64-mingw32-g++)
    if(_POSIX_GPP)
        set(MINGW_TRIPLET "x86_64-w64-mingw32")
    else()
        set(MINGW_TRIPLET "x86_64-w64-mingw32ucrt")
    endif()
endif()

find_program(MINGW_C_COMPILER
    NAMES ${MINGW_TRIPLET}-gcc-posix ${MINGW_TRIPLET}-gcc
    REQUIRED
)
find_program(MINGW_CXX_COMPILER
    NAMES ${MINGW_TRIPLET}-g++-posix ${MINGW_TRIPLET}-g++
    REQUIRED
)
find_program(MINGW_RC_COMPILER
    NAMES ${MINGW_TRIPLET}-windres
    REQUIRED
)

set(CMAKE_C_COMPILER   "${MINGW_C_COMPILER}")
set(CMAKE_CXX_COMPILER "${MINGW_CXX_COMPILER}")
set(CMAKE_RC_COMPILER  "${MINGW_RC_COMPILER}")

set(CMAKE_FIND_ROOT_PATH
    "/usr/${MINGW_TRIPLET}"
    ${CMAKE_PREFIX_PATH}
)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
