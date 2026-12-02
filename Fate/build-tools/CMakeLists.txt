# CMake build of Fate's port for the MiSTer hybrid core (the jfSW core), after the Skilander
# and Witchaven ports' CMakeLists.txt: classic software renderer only, SDL2 with the MiSTer
# drivers, the engine of ItsDanik's "mister" branch (jfbuild/). With MISTER_HYBRID off it is
# the x86 host build for checks (SDL2 with the dummy drivers, frames captured to files).
cmake_minimum_required(VERSION 3.16)
project(jffate C)

option(MISTER_HYBRID "Build for the MiSTer hybrid core (needs SDL2 with the MiSTer drivers)" ON)
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_EXTENSIONS ON)

find_package(SDL2 REQUIRED CONFIG)
find_package(SDL2_mixer REQUIRED CONFIG)
get_target_property(SDL2_INCLUDES SDL2::SDL2-static INTERFACE_INCLUDE_DIRECTORIES)
get_target_property(SDL2_MIXER_INCLUDES SDL2_mixer::SDL2_mixer-static INTERFACE_INCLUDE_DIRECTORIES)

set(ENGINE jfbuild/src)

file(GLOB GAME_SOURCES ${CMAKE_SOURCE_DIR}/src/*.c ${CMAKE_SOURCE_DIR}/src/data/*.c)

add_executable(jffate
	${ENGINE}/a-c.c
	${ENGINE}/asmprot.c
	${ENGINE}/baselayer.c
	${ENGINE}/cache1d.c
	${ENGINE}/compat.c
	${ENGINE}/crc32.c
	${ENGINE}/defs.c
	${ENGINE}/engine.c
	${ENGINE}/kplib.c
	${ENGINE}/mmulti.c
	${ENGINE}/osd.c
	${ENGINE}/pragmas.c
	${ENGINE}/scriptfile.c
	${ENGINE}/textfont.c
	${ENGINE}/talltextfont.c
	${ENGINE}/smalltextfont.c
	${ENGINE}/sdlayer2.c
	${ENGINE}/startwin_stub.c
	${ENGINE}/version.c

	${GAME_SOURCES}
)

target_include_directories(jffate PRIVATE src src/data jfbuild/include jfbuild/src ${SDL2_INCLUDES} ${SDL2_MIXER_INCLUDES})
target_compile_definitions(jffate PRIVATE RENDERTYPESDL=1 HAVE_SDL=2 _GNU_SOURCE)
if(MISTER_HYBRID)
	target_compile_definitions(jffate PRIVATE MISTER_HYBRID=1)
endif()
target_compile_options(jffate PRIVATE -fno-strict-aliasing -w)
target_link_libraries(jffate PRIVATE SDL2_mixer::SDL2_mixer-static SDL2::SDL2-static m)
