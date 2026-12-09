configure_file(version.h.in version.h @ONLY)

add_library(harness STATIC)

target_include_directories(harness
    PRIVATE
    .
    ${CMAKE_SOURCE_DIR}
    "${CMAKE_CURRENT_BINARY_DIR}"
    PUBLIC
    include
)

if(DETHRACE_FIX_BUGS)
    target_compile_definitions(harness PRIVATE DETHRACE_FIX_BUGS)
endif()

if(MSVC_42_FOR_RECCMP)
  target_link_libraries(harness PRIVATE brender inih compile_with_werror)
else()
  target_link_libraries(harness PRIVATE brender inih compile_with_werror)
endif()

if(NOT MSVC)
    target_compile_options(harness PRIVATE
        -Wall
        -Wextra
        -Wno-unused-parameter
    )
    add_compile_flag_if_supported(harness -Wstrict-prototypes LANGUAGES C)
else()
    target_compile_definitions(harness PRIVATE -D_CRT_SECURE_NO_WARNINGS)
endif()

if(IS_BIGENDIAN)
    target_compile_definitions(harness PRIVATE BR_ENDIAN_BIG=1)
else()
    target_compile_definitions(harness PRIVATE BR_ENDIAN_LITTLE=1)
endif()

target_sources(harness PRIVATE
    include/harness/compiler.h
    include/harness/hooks.h
    include/harness/trace.h
    include/harness/config.h
    include/harness/os.h
    include/harness/audio.h

    ascii_tables.h
    harness_trace.c
    harness.c
    harness.h

    platforms/null.c
    platforms/null.h

    "${CMAKE_CURRENT_BINARY_DIR}/version.h"
)

if(DETHRACE_SOUND_ENABLED)
    target_sources(harness PRIVATE audio/miniaudio.c)
    target_link_libraries(harness PRIVATE miniaudio stb)
else()
    target_sources(harness PRIVATE audio/null.c)
endif()

if(MSVC_42_FOR_RECCMP)
    # we don't currently care about running it, just get it compiled!
    target_sources(harness PRIVATE os/null.c)
elseif(WIN32)
    target_sources(harness PRIVATE os/windows.c)
    target_link_libraries(harness PRIVATE dbghelp ws2_32 iphlpapi)
elseif(APPLE)
    target_sources(harness PRIVATE os/macos.c)
elseif(UNIX)
    target_sources(harness PRIVATE os/linux.c)
else()
    message(FATAL_ERROR "Unsupported or unknown platform: ${CMAKE_SYSTEM_NAME}")
endif()

if(DETHRACE_PLATFORM_SDL1)
    target_sources(harness PRIVATE
        platforms/sdl1.c
        platforms/sdl1_scancode_to_dinput.h
        platforms/sdl1_syms.h
    )
    target_compile_definitions(harness PRIVATE DETHRACE_PLATFORM_SDL1)

    if(DETHRACE_PLATFORM_SDL_DYNAMIC)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/platforms/sdl1.c" APPEND PROPERTY INCLUDE_DIRECTORIES "$<TARGET_PROPERTY:SDL::SDL,INTERFACE_INCLUDE_DIRECTORIES>")
        get_filename_component(sdl_library_directory "${SDL_LIBRARY}" DIRECTORY)
        set_property(GLOBAL APPEND PROPERTY DETHRACE_BUILD_RPATHS "${sdl_library_directory}")
    else()
        target_include_directories(harness PRIVATE ${SDL_INCLUDE_DIR})
        target_link_libraries(harness PRIVATE ${SDL_LIBRARIES})
    endif()
endif()

if(DETHRACE_PLATFORM_SDL2)
    target_sources(harness PRIVATE
        platforms/sdl2.c
        platforms/sdl2_scancode_map.h
        platforms/sdl2_syms.h
    )
    target_compile_definitions(harness PRIVATE DETHRACE_PLATFORM_SDL2)

    if(DETHRACE_PLATFORM_SDL_DYNAMIC)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/platforms/sdl2.c" APPEND PROPERTY INCLUDE_DIRECTORIES "$<TARGET_PROPERTY:SDL2::SDL2,INTERFACE_INCLUDE_DIRECTORIES>")
        set_property(GLOBAL APPEND PROPERTY DETHRACE_BUILD_RPATHS "$<TARGET_FILE_DIR:SDL2::SDL2>")
    else()
        target_link_libraries(harness PRIVATE SDL2::SDL2)
    endif()

    if(CMAKE_C_COMPILER_ID MATCHES "TinyCC")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/platforms/sdl2.c" APPEND PROPERTY COMPILE_DEFINITIONS "SDL_DISABLE_IMMINTRIN_H")
    endif()
endif()

if(DETHRACE_PLATFORM_SDL3)
    target_sources(harness PRIVATE
        platforms/sdl3.c
        platforms/sdl2_scancode_map.h
        platforms/sdl3_syms.h
    )
    target_compile_definitions(harness PRIVATE DETHRACE_PLATFORM_SDL3)
    if(DETHRACE_PLATFORM_SDL_DYNAMIC)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/platforms/sdl3.c" APPEND PROPERTY INCLUDE_DIRECTORIES "$<TARGET_PROPERTY:SDL3::SDL3,INTERFACE_INCLUDE_DIRECTORIES>")
        set_property(GLOBAL APPEND PROPERTY DETHRACE_BUILD_RPATHS "$<TARGET_FILE_DIR:SDL3::SDL3>")
    else()
        target_link_libraries(harness PRIVATE SDL3::SDL3)
    endif()
endif()

if(DETHRACE_PLATFORM_MISTER)
    target_sources(harness PRIVATE
        platforms/mister.c
        platforms/mister_audio.c
        platforms/mister_audio.h
        platforms/mister_fpga.c
        platforms/mister_fpga.h
        platforms/mister_input.c
        platforms/mister_input.h
        platforms/mister_rast.c
        platforms/mister_rast.h
    )
    # The hybrid core library of Hybrid_MiSTer (its hps/ folder, the hybrid/
    # submodule of Dethrace_MiSTer): -DMISTER_HYBRID_HPS=<path>
    if(NOT MISTER_HYBRID_HPS)
        message(FATAL_ERROR "DETHRACE_PLATFORM_MISTER needs -DMISTER_HYBRID_HPS=<Hybrid_MiSTer/hps>")
    endif()
    file(GLOB MISTER_HYBRID_SOURCES "${MISTER_HYBRID_HPS}/*.c")
    target_sources(harness PRIVATE ${MISTER_HYBRID_SOURCES})
    target_include_directories(harness PUBLIC "${MISTER_HYBRID_HPS}")
    target_compile_definitions(harness PRIVATE DETHRACE_PLATFORM_MISTER)
    target_link_libraries(harness PRIVATE rt pthread m)
    # The Pinedra GPU core (games/Carmageddon/PINEDRA.md): --opengl draws through
    # glrend into an SDL2 OpenGL window, the hybrid library on its Pinedra bridge
    option(DETHRACE_MISTER_PINEDRA "MiSTer platform: an OpenGL window for the Pinedra GPU core" OFF)
    if(DETHRACE_MISTER_PINEDRA)
        find_package(SDL2 CONFIG REQUIRED)
        target_link_libraries(harness PRIVATE SDL2::SDL2)
        target_compile_definitions(harness PRIVATE DETHRACE_MISTER_PINEDRA MISTER_PINEDRA)
        target_sources(harness PRIVATE "${MISTER_HYBRID_HPS}/../pinedra/mister_pinedra_gl.c")
        if(BRENDER_GL1)
            target_compile_definitions(harness PRIVATE BRENDER_GL1)
        endif()
        # mister_pinedra_gl.c and the screenshots call libGL directly (glrend's GL 3.1 path loads its own)
        if(BRENDER_GL1_LIBRARY)
            target_link_libraries(harness PRIVATE "${BRENDER_GL1_LIBRARY}")
        else()
            find_library(DETHRACE_GL_LIBRARY NAMES GL REQUIRED)
            target_link_libraries(harness PRIVATE "${DETHRACE_GL_LIBRARY}")
        endif()
    endif()
endif()

if(DETHRACE_PLATFORM_SDL_DYNAMIC)
    target_compile_definitions(harness PRIVATE DETHRACE_SDL_DYNAMIC)
    target_link_libraries(harness PRIVATE ${CMAKE_DL_LIBS})
endif()


