cmake_minimum_required(VERSION 3.13...4.3)
project(Limeboy VERSION 0.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compilation config
# -------------------------------------------
add_executable(${PROJECT_NAME})
if (WIN32)
target_compile_definitions(${PROJECT_NAME} PRIVATE _WIN32)
elseif (APPLE)
# ...
else()
dkp_target_generate_symbol_list(${PROJECT_NAME})
endif()
target_compile_options(${PROJECT_NAME} PRIVATE -O2 -Wall -Wimplicit-fallthrough)
# -------------------------------------------

# Core source files
# -------------------------------------------
target_include_directories(${PROJECT_NAME} PRIVATE src)
target_sources(${PROJECT_NAME} PRIVATE
	src/Limeboy/GB.hpp
	src/Limeboy/gb/CPU.cpp
	src/Limeboy/gb/MMU.cpp
	src/Limeboy/gb/PPU.cpp
	src/Limeboy/gba/ARM7TDMI.cpp
	src/Limeboy/gba/ARM7TDMI_instr_arm.cpp
	src/Limeboy/gba/ARM7TDMI_instr_thumb.cpp
	src/Limeboy/gba/PPU.cpp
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
		src/main.cpp
	)
# -------------------------------------------
endif()