cmake_minimum_required(VERSION 3.30)

#
# Set up project metadata and init project
#
include(cmake/ProjectMetadata.cmake)
setupProjectMetadata()

project(${PROJECT_NAME}
    VERSION ${PROJECT_VERSION}
    DESCRIPTION "${PROJECT_DESCRIPTION}"
    HOMEPAGE_URL "${PROJECT_HOMEPAGE_URL}"
    LANGUAGES ${PROJECT_LANGUAGES}
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)


#
# Project variables and options
#
set(QHR_ENABLE_TESTING
    ON
    CACHE BOOL "Enable unit testing. Note that Google test library must be
    installed on properly configrued on your sysytem"
)
option(QHR_BUILD_EXMAPLES "Build examples" ON)
option(ENABLE_SANITIZERS "Enable Clang sanitizers" ON)
option(ENABLE_CLANG_TIDY "Enable Clang Tidy" ON)

set(MAIN_TARGET_NAME ${PROJECT_NAME})


#
# Set up project target and find required packages
#
find_package(QT NAMES Qt6 Qt5)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Network Qml)

set(CMAKE_AUTOMOC ON)

set(SOURCE_FILES
    src/http/http_client.hpp
    src/http/http_client.cpp
    src/http/http_reply.hpp
    src/http/http_reply.cpp
    src/http/http_request.hpp
    src/http/http_request.cpp
    src/http/http_response.hpp
    src/http/http_response.cpp
    src/qml_http_request_global.hpp
    src/qml_integration/qml_http_request.hpp
    src/qml_integration/qml_http_request.cpp
)

if(QT_VERSION_MAJOR EQUAL 6)
    set(qml_module_output_dir "${CMAKE_BINARY_DIR}/QMLHttpRequest")
    set(qml_module_typeinfo QMLHttpRequest.qmltypes)
    qt_add_qml_module(${MAIN_TARGET_NAME}
        URI "QMLHttpRequest"
        OUTPUT_DIRECTORY "${qml_module_output_dir}"
        RESOURCE_PREFIX ":/qt/qml/"
        SHARED
        CLASS_NAME QMLHttpRequestPlugin
        NO_GENERATE_PLUGIN_SOURCE
        NO_PLUGIN_OPTIONAL
        NO_GENERATE_QMLTYPES
        TYPEINFO "${qml_module_typeinfo}"
        VERSION ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
        SOURCES
            ${SOURCE_FILES}
        )
    target_sources(${MAIN_TARGET_NAME}plugin PRIVATE src/qml_integration/qml_http_request_plugin.cpp)
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/src/qml_integration/${qml_module_typeinfo}"
        "${qml_module_output_dir}/${qml_module_typeinfo}"
        COPYONLY
    )
else()
    add_library(${MAIN_TARGET_NAME} SHARED
        ${SOURCE_FILES}
    )
endif()

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/config.hpp.in
    ${CMAKE_CURRENT_BINARY_DIR}/src/config.hpp
)

#
# Subdirectories and cmake scripts
#
include(cmake/ClangTidy.cmake)
include(cmake/ClangSanitizers.cmake)

setupClangTidy(${MAIN_TARGET_NAME})
enableClangSanitizers(${MAIN_TARGET_NAME})


#
# Target (or global) properties
#
include_directories(
    ${CMAKE_CURRENT_BINARY_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_definitions(${MAIN_TARGET_NAME} PRIVATE QMLHTTPREQUEST_LIBRARY)
target_link_libraries(${MAIN_TARGET_NAME} PUBLIC
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Network
    Qt${QT_VERSION_MAJOR}::Qml
)


if (QHR_ENABLE_TESTING)
    # Add tests subdirectory
    add_subdirectory(tests/)
endif()

if (QHR_BUILD_EXMAPLES)
    add_subdirectory(examples/)
endif()
