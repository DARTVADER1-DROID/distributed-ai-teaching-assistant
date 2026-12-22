cmake_minimum_required(VERSION 3.21)

project(TeachingAssistantRuntime
    VERSION 0.1.0
    DESCRIPTION "Qt Widgets desktop runtime for the AI teaching assistant"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC OFF)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets)

add_executable(teaching_assistant_runtime
    app/main.cpp
    src/ui/main_window.cpp
    include/ui/main_window.h
)

target_include_directories(teaching_assistant_runtime
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(teaching_assistant_runtime
    PRIVATE
        Qt6::Widgets
)

target_compile_features(teaching_assistant_runtime PRIVATE cxx_std_17)

if(MSVC)
    target_compile_options(teaching_assistant_runtime PRIVATE /W4 /permissive-)
else()
    target_compile_options(teaching_assistant_runtime PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(GNUInstallDirs)
install(TARGETS teaching_assistant_runtime
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
