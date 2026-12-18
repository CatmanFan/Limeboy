cmake_minimum_required(VERSION 3.13...4.3)
project(Limeboy VERSION 0.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compilation config
# -------------------------------------------

# GPROF compatibility
# set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -no-pie -g -pg")

add_executable(${PROJECT_NAME})
if (WIN32)
	target_compile_definitions(${PROJECT_NAME} PRIVATE LIMEBOY_SDL2__)
	target_compile_options(${PROJECT_NAME} PRIVATE -Ofast -march=native -flto=auto -fpie -Wall -Wimplicit-fallthrough)
endif()
if (APPLE)
	target_compile_definitions(${PROJECT_NAME} PRIVATE LIMEBOY_SDL2__)
	target_compile_options(${PROJECT_NAME} PRIVATE -Ofast -march=native -flto=auto -fpie -Wall -Wimplicit-fallthrough)
endif()
if (NINTENDO_3DS)
	target_compile_definitions(${PROJECT_NAME} PRIVATE LIMEBOY_3DS__)
	dkp_target_generate_symbol_list(${PROJECT_NAME})
	target_compile_options(${PROJECT_NAME} PRIVATE -Ofast -Wall -Wimplicit-fallthrough)
endif()

# -------------------------------------------

# Core source files
# -------------------------------------------
target_include_directories(${PROJECT_NAME} PRIVATE src)
target_sources(${PROJECT_NAME} PRIVATE
	src/Limeboy/GB.hpp
	src/Limeboy/gb/CPU.cpp
	src/Limeboy/gb/MMU.cpp
	src/Limeboy/gb/PPU.cpp
	src/Limeboy/gb/APU.cpp
	src/Limeboy/gba/ARM7TDMI.cpp
	src/Limeboy/gba/ARM7TDMI_instr_arm.cpp
	src/Limeboy/gba/ARM7TDMI_instr_thumb.cpp
	src/Limeboy/gba/PPU.cpp
	src/Limeboy/gba/APU.cpp
	src/Limeboy/gba/MemBus.cpp
)

# Platform build specific
# -------------------------------------------

if (WIN32 OR APPLE)
# -------------------------------------------
	# Libraries
	# ************
	find_package(SDL2 REQUIRED)
	include_directories(${SDL2_INCLUDE_DIRS})
	target_link_libraries(${PROJECT_NAME} PRIVATE ${SDL2_LIBRARIES})

	# Dear ImGUI library
	set (IMGUI_DIR ../miniCDi/src/platforms/common/imgui)
	target_include_directories(${PROJECT_NAME} PRIVATE ${IMGUI_DIR})
	target_sources(${PROJECT_NAME} PRIVATE
		${IMGUI_DIR}/imgui.cpp
		${IMGUI_DIR}/imgui_demo.cpp
		${IMGUI_DIR}/imgui_draw.cpp
		${IMGUI_DIR}/imgui_tables.cpp
		${IMGUI_DIR}/imgui_widgets.cpp
		${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp
		${IMGUI_DIR}/backends/imgui_impl_sdlrenderer2.cpp
	)

	target_sources(${PROJECT_NAME} PRIVATE
		src/main_sdl2.cpp
	)
# -------------------------------------------
endif()

if (NINTENDO_3DS)
# -------------------------------------------
	# Libraries
	# ************
	target_link_libraries(${PROJECT_NAME} PRIVATE -lcitro2d -lcitro3d)

	# Source files/directories
	# ************
	target_sources(${PROJECT_NAME} PRIVATE
		src/main_3ds.cpp
	)

	# Build package
	# ************
	ctr_generate_smdh(${PROJECT_NAME}.smdh
		NAME "Limeboy"
		DESCRIPTION "GB/GBA emulator (experimental)"
		AUTHOR "Mr._Lechkar"
	)

	ctr_create_3dsx(${PROJECT_NAME}
		SMDH ${PROJECT_NAME}.smdh
	)
# -------------------------------------------
endif()