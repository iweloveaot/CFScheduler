cmake_minimum_required(VERSION 3.16)
project(CFSSimulator VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_GUI "Build the Qt Widgets interface" ON)
include(CTest)

add_library(scheduler_core
    simulator.cpp cfs_scheduler.cpp run_queue.cpp
    simulator.h cfs_scheduler.h run_queue.h cpu.h task.h
    lib/dynamic_array.h lib/dynamic_array.tpp lib/exceptions.h)
target_include_directories(scheduler_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
if(MSVC)
    target_compile_options(scheduler_core PUBLIC /utf-8 /W4)
else()
    target_compile_options(scheduler_core PUBLIC -Wall -Wextra -Wpedantic)
endif()

if(BUILD_TESTING)
    add_executable(scheduler_tests tests/scheduler_tests_main.cpp)
    target_link_libraries(scheduler_tests PRIVATE scheduler_core)
    add_test(NAME scheduler COMMAND scheduler_tests)
endif()

if(BUILD_GUI)
    find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets)
    set(CMAKE_AUTOMOC ON)
    add_library(scheduler_widgets
        gui/main_window.cpp gui/main_window.h
        gui/dialogs.cpp gui/dialogs.h
        gui/ui_helpers.cpp gui/ui_helpers.h)
    target_link_libraries(scheduler_widgets PUBLIC scheduler_core Qt6::Widgets)
    add_executable(cfs_simulator WIN32 gui/main.cpp)
    target_link_libraries(cfs_simulator PRIVATE scheduler_widgets)

endif()
