cmake_minimum_required(VERSION 3.30)

include(cmake/ProjectMetadata.cmake)
setupProjectMetadata()
message(STATUS "${PROJECT_NAME} version ${PROJECT_VERSION}")

project(${PROJECT_NAME}
    VERSION ${PROJECT_VERSION}
    DESCRIPTION "${PROJECT_DESCRIPTION}"
    HOMEPAGE_URL "${PROJECT_HOMEPAGE_URL}"
    LANGUAGES ${PROJECT_LANGUAGES}
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/config.hpp.in
    ${CMAKE_CURRENT_BINARY_DIR}/src/config.hpp
)

set(QHR_ENABLE_TESTING
    ON
    CACHE BOOL "Enable unit testing. Note that Google test library must be
    installed on properly configrued on your sysytem"
)

include_directories(
    ${CMAKE_CURRENT_BINARY_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

find_package(QT NAMES Qt6 Qt5)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Network Qml)

set(CMAKE_AUTOMOC ON)

set(SOURCE_FILES
    src/qmlhttprequest_global.hpp
    src/request.hpp
    src/request.cpp
    src/qmlhttprequest.hpp
    src/qmlhttprequest.cpp
    src/response.hpp
    src/response.cpp
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_add_qml_module(${PROJECT_NAME}
        URI "QMLHttpRequest"
        OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/QMLHttpRequest
        RESOURCE_PREFIX ":/qt/qml/"
        SHARED
        VERSION ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
        SOURCES
            ${SOURCE_FILES}
        )
else()
    add_library(${PROJECT_NAME} SHARED
        ${SOURCE_FILES}
    )
endif()

target_compile_definitions(${PROJECT_NAME} PRIVATE QMLHTTPREQUEST_LIBRARY)
target_link_libraries(${PROJECT_NAME} PUBLIC
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Network
    Qt${QT_VERSION_MAJOR}::Qml
)

if (QHR_ENABLE_TESTING)
    # Add tests subdirectory
    add_subdirectory("tests/")
endif()
