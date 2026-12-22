cmake_minimum_required(VERSION 3.21)
project(TeachingAssistantRuntime VERSION 0.2.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC OFF)
set(CMAKE_AUTORCC ON)
find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Multimedia)
find_package(OpenCV 4 REQUIRED COMPONENTS core imgproc dnn)
add_executable(teaching_assistant_runtime
    app/main.cpp
    include/contracts/video_frame.h
    include/contracts/detection.h
    include/contracts/hand_raise_result.h
    include/camera/camera_service.h
    include/ai/yolo/yolo_service.h
    include/hand_raise/hand_raise_service.h
    include/application/application_coordinator.h
    include/ui/camera_panel.h
    include/ui/main_window.h
    src/camera/camera_service.cpp
    src/ai/yolo/yolo_service.cpp
    src/hand_raise/hand_raise_service.cpp
    src/application/application_coordinator.cpp
    src/ui/camera_panel.cpp
    src/ui/main_window.cpp
)
target_include_directories(teaching_assistant_runtime PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include ${OpenCV_INCLUDE_DIRS})
target_link_libraries(teaching_assistant_runtime PRIVATE Qt6::Widgets Qt6::Multimedia ${OpenCV_LIBS})
target_compile_features(teaching_assistant_runtime PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(teaching_assistant_runtime PRIVATE /W4 /permissive-)
else()
    target_compile_options(teaching_assistant_runtime PRIVATE -Wall -Wextra -Wpedantic)
endif()
include(GNUInstallDirs)
install(TARGETS teaching_assistant_runtime RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
