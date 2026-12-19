# Gunman Chronicles' game libraries for the MiSTer's ARM (Cortex-A9, hard float), with the GCC 14 cross compiler of
# ~/ionfury/bin (glibc 2.27, as the other Pinedra ports). Used by build_gamelibs.sh. WindyCityJess, 2026-12-18.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_C_COMPILER arm-linux-gnueabihf-gcc)
set(CMAKE_CXX_COMPILER arm-linux-gnueabihf-g++)
# char is unsigned on ARM and signed on the x86 the game was written for: keep x86's
set(CMAKE_CXX_FLAGS_INIT "-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -marm -fsigned-char")
# one unwinder: the MiSTer's libgcc_s (static libgcc beside glibc's backtrace mixed two, docs: pinedra_on_ss1)
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-shared-libgcc")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
