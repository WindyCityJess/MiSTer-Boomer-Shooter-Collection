# CMake build of Skilander's host for the MiSTer hybrid core (the jfSW core), after
# the Witchaven port's CMakeLists.txt: classic software renderer only, SDL2 with the
# MiSTer drivers, the engine of ItsDanik's "mister" branch (jfbuild/), Lua 5.3.6 built
# in (third/lua-5.3.6), Ken's KDM sound from jfbuild's kenbuild (src/kdmsound*.c).
cmake_minimum_required(VERSION 3.16)
project(jfskilander C)

option(MISTER_HYBRID "Build for the MiSTer hybrid core (needs SDL2 with the MiSTer drivers)" ON)
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_EXTENSIONS ON)

find_package(SDL2 REQUIRED CONFIG)
get_target_property(SDL2_INCLUDES SDL2::SDL2-static INTERFACE_INCLUDE_DIRECTORIES)

set(ENGINE jfbuild/src)
set(LUA ${LUA_DIR})
if(NOT LUA)
	set(LUA $ENV{HOME}/ionfury/third/lua-5.3.6/src)
endif()

set(LUA_SOURCES
	${LUA}/lapi.c ${LUA}/lauxlib.c ${LUA}/lbaselib.c ${LUA}/lbitlib.c ${LUA}/lcode.c
	${LUA}/lcorolib.c ${LUA}/lctype.c ${LUA}/ldblib.c ${LUA}/ldebug.c ${LUA}/ldo.c
	${LUA}/ldump.c ${LUA}/lfunc.c ${LUA}/lgc.c ${LUA}/linit.c ${LUA}/liolib.c
	${LUA}/llex.c ${LUA}/lmathlib.c ${LUA}/lmem.c ${LUA}/loadlib.c ${LUA}/lobject.c
	${LUA}/lopcodes.c ${LUA}/loslib.c ${LUA}/lparser.c ${LUA}/lstate.c ${LUA}/lstring.c
	${LUA}/lstrlib.c ${LUA}/ltable.c ${LUA}/ltablib.c ${LUA}/ltm.c ${LUA}/lundump.c
	${LUA}/lutf8lib.c ${LUA}/lvm.c ${LUA}/lzio.c)
set_source_files_properties(${LUA_SOURCES} PROPERTIES COMPILE_DEFINITIONS "LUA_USE_POSIX;LUA_COMPAT_5_2")
set_source_files_properties(src/kdmsound.c src/kdmsound_sdl2.c PROPERTIES COMPILE_DEFINITIONS "KDMSOUND_INTERNAL")

add_executable(jfskilander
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

	${LUA_SOURCES}

	src/kdmsound.c
	src/kdmsound_sdl2.c
	src/skilander.c
	src/luabind.c
	src/mister_port.c
	src/mister_crash.c
)

target_include_directories(jfskilander PRIVATE
	src jfbuild/include jfbuild/src ${LUA} ${SDL2_INCLUDES})
target_compile_definitions(jfskilander PRIVATE
	MISTER_HYBRID=1 RENDERTYPESDL=1 HAVE_SDL=2 _GNU_SOURCE)
target_compile_options(jfskilander PRIVATE -fno-strict-aliasing -w)
target_link_libraries(jfskilander PRIVATE SDL2::SDL2-static m)
