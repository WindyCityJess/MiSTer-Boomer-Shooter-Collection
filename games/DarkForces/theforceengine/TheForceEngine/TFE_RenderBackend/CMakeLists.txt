file(GLOB SOURCES "*.cpp")
target_sources(tfe PRIVATE ${SOURCES})

if(MISTER_HYBRID)
	add_subdirectory(MiSTer/)
else()
	add_subdirectory(Win32OpenGL/)
endif()
