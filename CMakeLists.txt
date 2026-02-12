cmake_minimum_required(VERSION 3.16)
project(geometry_visualizer)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)  # Enable automatic .ui file processing

# Set Qt6 path - adjust this to your Qt installation directory
# Default: C:/Qt/6.x.x/msvc2022_64 or C:/Qt/6.x.x/gcc_64
if(NOT CMAKE_PREFIX_PATH)
    # Try common Qt6 installation paths on Windows
    if(EXISTS "C:/Qt")
        file(GLOB QT_VERSIONS "C:/Qt/6*")
        list(SORT QT_VERSIONS)
        list(REVERSE QT_VERSIONS)
        list(GET QT_VERSIONS 0 QT_VERSION_PATH)
        if(EXISTS "${QT_VERSION_PATH}/msvc2022_64")
            set(CMAKE_PREFIX_PATH "${QT_VERSION_PATH}/msvc2022_64")
        elseif(EXISTS "${QT_VERSION_PATH}/gcc_64")
            set(CMAKE_PREFIX_PATH "${QT_VERSION_PATH}/gcc_64")
        elseif(EXISTS "${QT_VERSION_PATH}/mingw_64")
            set(CMAKE_PREFIX_PATH "${QT_VERSION_PATH}/mingw_64")
        endif()
    endif()
endif()
set(CMAKE_PREFIX_PATH "C:/Qt/6.10.0/mingw_64")
find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network)

add_executable(geometry_visualizer
    main.cpp
)

target_link_libraries(geometry_visualizer
    Qt6::Core
    Qt6::Widgets
    Qt6::Network
)