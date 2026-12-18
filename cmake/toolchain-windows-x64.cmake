# Cross-compilation toolchain for Windows x64 using Clang + LLD + xwin (MSVC CRT/SDK)
# and Qt 6 built for win64_msvc2022_64. Intended for CI/verification on Linux.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

if(NOT DEFINED TOOLCHAIN_ROOT)
    if(DEFINED ENV{TOOLCHAIN_ROOT})
        set(TOOLCHAIN_ROOT "$ENV{TOOLCHAIN_ROOT}")
    else()
        set(TOOLCHAIN_ROOT "/home/opencode/toolchain")
    endif()
endif()

if(EXISTS "${TOOLCHAIN_ROOT}/llvm20/root/usr/lib/llvm-20/bin/clang")
    set(LLVM_BIN "${TOOLCHAIN_ROOT}/llvm20/root/usr/lib/llvm-20/bin")
    set(CLANG_RESOURCE_INC "${TOOLCHAIN_ROOT}/llvm20/root/usr/lib/llvm-20/lib/clang/20/include")
else()
    set(LLVM_BIN "${TOOLCHAIN_ROOT}/llvm/usr/bin")
    set(CLANG_RESOURCE_INC "${TOOLCHAIN_ROOT}/llvm/usr/lib/llvm-18/lib/clang/18/include")
endif()
set(XWIN_ROOT "${TOOLCHAIN_ROOT}/xwin")

set(CMAKE_C_COMPILER "${LLVM_BIN}/clang")
set(CMAKE_CXX_COMPILER "${LLVM_BIN}/clang++")
set(CMAKE_AR "${LLVM_BIN}/llvm-ar" CACHE FILEPATH "")
set(CMAKE_RC_COMPILER "${LLVM_BIN}/llvm-rc" CACHE FILEPATH "")
set(CMAKE_LINKER "${LLVM_BIN}/ld.lld" CACHE FILEPATH "")
set(CMAKE_C_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_CXX_COMPILER_TARGET x86_64-pc-windows-msvc)

set(_common_flags "-msse2 -fms-runtime-lib=dll -nostdinc++ \
-isystem ${CLANG_RESOURCE_INC} \
-isystem ${XWIN_ROOT}/crt/include \
-isystem ${XWIN_ROOT}/sdk/include/ucrt \
-isystem ${XWIN_ROOT}/sdk/include/um \
-isystem ${XWIN_ROOT}/sdk/include/shared \
-DWIN32 -D_WIN32 -DWIN64 -D_WIN64 -DUNICODE -D_UNICODE -DQT_DLL -D_CRT_SECURE_NO_WARNINGS")
set(CMAKE_C_FLAGS_INIT "${_common_flags} -fms-extensions -fms-compatibility -fdelayed-template-parsing")
set(CMAKE_CXX_FLAGS_INIT "${_common_flags} -fms-extensions -fms-compatibility -fdelayed-template-parsing -std=c++17")
set(CMAKE_EXE_LINKER_FLAGS_INIT "--target=x86_64-pc-windows-msvc -fuse-ld=lld -fms-runtime-lib=dll \
-Wl,/nodefaultlib:libcmt,/nodefaultlib:libucrt,/nodefaultlib:libvcruntime,/subsystem:console \
-L${XWIN_ROOT}/crt/lib/x86_64 -L${XWIN_ROOT}/sdk/lib/um/x86_64 -L${XWIN_ROOT}/sdk/lib/ucrt/x86_64")
set(CMAKE_CXX_STANDARD_LIBRARIES "-lucrt -lvcruntime -lmsvcrt -lkernel32 -luser32 -lgdi32 -lwinspool -lshell32 -lole32 -loleaut32 -luuid -lcomdlg32 -ladvapi32" CACHE STRING "")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
