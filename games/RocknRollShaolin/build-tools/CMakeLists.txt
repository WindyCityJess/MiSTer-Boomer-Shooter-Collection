# CMake build of Rock'n Shaolin's host (jfshaolin) for the MiSTer hybrid core (the jfSW core), after
# the Witchaven port's CMakeLists.txt: classic software renderer only, SDL2 with the MiSTer drivers,
# the engine and sound library of ItsDanik's "mister" branches (jfbuild/, jfaudiolib/). With
# MISTER_HYBRID off it is the x86 test build on a desktop SDL2 (SDL_VIDEODRIVER=dummy for captures).
cmake_minimum_required(VERSION 3.16)
project(jfshaolin C)

option(MISTER_HYBRID "Build for the MiSTer hybrid core (needs SDL2 with the MiSTer drivers)" ON)
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_EXTENSIONS ON)

find_package(SDL2 REQUIRED CONFIG)
get_target_property(SDL2_INCLUDES SDL2::SDL2-static INTERFACE_INCLUDE_DIRECTORIES)

set(ENGINE jfbuild/src)
set(AUDIO jfaudiolib/src)

set(AUDIO_SOURCES
	${AUDIO}/drivers.c
	${AUDIO}/fx_man.c
	${AUDIO}/cd.c
	${AUDIO}/multivoc.c
	${AUDIO}/mix.c
	${AUDIO}/mixst.c
	${AUDIO}/pitch.c
	${AUDIO}/music.c
	${AUDIO}/midi.c
	${AUDIO}/driver_nosound.c
	${AUDIO}/driver_sdl.c
	${AUDIO}/gmtimbre.c
	${AUDIO}/asssys.c)
if(MISTER_HYBRID)
	list(APPEND AUDIO_SOURCES ${AUDIO}/driver_misterfm.c)
endif()

add_executable(jfshaolin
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

	${AUDIO_SOURCES}

	src/lsp_main.c
	src/lsp_data.c
	src/lsp_game.c
	src/lsp_player.c
	src/lsp_sectors.c
	src/lsp_sprites.c
	src/lsp_enemies.c
	src/lsp_weapons.c
	src/lsp_view.c
	src/lsp_anim.c
	src/lsp_sound.c
	src/lsp_input.c
	src/lsp_save.c
	src/lsp_menu.c
	src/mister_port.c
	src/mister_crash.c
)

target_include_directories(jfshaolin PRIVATE
	src jfbuild/include jfbuild/src jfaudiolib/include jfaudiolib/src
	${SDL2_INCLUDES})
target_compile_definitions(jfshaolin PRIVATE RENDERTYPESDL=1 HAVE_SDL=2 _GNU_SOURCE)
if(MISTER_HYBRID)
	target_compile_definitions(jfshaolin PRIVATE MISTER_HYBRID=1)
endif()
target_compile_options(jfshaolin PRIVATE -fno-strict-aliasing -w)
target_link_libraries(jfshaolin PRIVATE SDL2::SDL2-static m)
