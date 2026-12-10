cmake_minimum_required(VERSION 3.28)

# the only place that names the program; the code reads the display name and the identifier from here
project(worktree_cleaner LANGUAGES CXX)
set(APPLICATION_DISPLAY_NAME "Worktree Cleaner")
set(APPLICATION_IDENTIFIER "WorktreeCleaner")

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
   message(FATAL_ERROR "${PROJECT_NAME} uses the Win32 and Direct3D 11 backends and only builds on Windows")
endif()

include(FetchContent)

FetchContent_Declare(
   imgui
   GIT_REPOSITORY https://github.com/ocornut/imgui.git
   GIT_TAG v1.91.8
   GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
   ${imgui_SOURCE_DIR}/imgui.cpp
   ${imgui_SOURCE_DIR}/imgui_demo.cpp
   ${imgui_SOURCE_DIR}/imgui_draw.cpp
   ${imgui_SOURCE_DIR}/imgui_tables.cpp
   ${imgui_SOURCE_DIR}/imgui_widgets.cpp
   ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
   ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_compile_definitions(imgui PUBLIC UNICODE _UNICODE)

add_executable(${PROJECT_NAME} WIN32
   src/agentsessions.cpp
   src/agentsessions.h
   src/applicationinfo.h
   src/cachespanel.cpp
   src/cachespanel.h
   src/cachecleaner.cpp
   src/cachecleaner.h
   src/cleanupsettings.h
   src/directorytree.cpp
   src/directorytree.h
   src/diskscanner.cpp
   src/diskscanner.h
   src/formatting.cpp
   src/formatting.h
   src/inventory.cpp
   src/inventory.h
   src/main.cpp
   src/mainwindow.cpp
   src/mainwindow.h
   src/pathutils.cpp
   src/pathutils.h
   src/processrunner.cpp
   src/processrunner.h
   src/removaldialog.cpp
   src/removaldialog.h
   src/repositoriespanel.cpp
   src/repositoriespanel.h
   src/repository.h
   src/repositorymaintenance.cpp
   src/repositorymaintenance.h
   src/shellactions.cpp
   src/shellactions.h
   src/spacepanel.cpp
   src/spacepanel.h
   src/treemap.cpp
   src/treemap.h
   src/uilayout.cpp
   src/uilayout.h
   src/uistyle.cpp
   src/uistyle.h
   src/uiwidgets.cpp
   src/uiwidgets.h
   src/worktree.cpp
   src/worktree.h
   src/worktreeinspector.cpp
   src/worktreeinspector.h
   src/worktreeremover.cpp
   src/worktreeremover.h
   src/worktreespanel.cpp
   src/worktreespanel.h
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
   NOMINMAX
   WIN32_LEAN_AND_MEAN
   APPLICATION_DISPLAY_NAME="${APPLICATION_DISPLAY_NAME}"
   APPLICATION_IDENTIFIER="${APPLICATION_IDENTIFIER}"
)
target_compile_options(${PROJECT_NAME} PRIVATE /W4 /utf-8 /permissive-)
target_link_libraries(${PROJECT_NAME} PRIVATE imgui d3d11 d3dcompiler dxgi shell32)
