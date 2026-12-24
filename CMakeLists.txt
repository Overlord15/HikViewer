cmake_minimum_required(VERSION 3.16)
project(HikViewer VERSION 1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Multimedia)

add_executable(HikViewer
    src/main.cpp
    packaging/app.rc
    src/MainWindow.h    src/MainWindow.cpp
    src/GridView.h      src/GridView.cpp
    src/CameraTile.h    src/CameraTile.cpp
    src/CameraStream.h  src/CameraStream.cpp
    src/HikvisionUrl.h
)
target_link_libraries(HikViewer PRIVATE Qt6::Widgets Qt6::Multimedia)

set_target_properties(HikViewer PROPERTIES WIN32_EXECUTABLE ON)
