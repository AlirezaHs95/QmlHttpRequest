cmake_minimum_required(VERSION 3.30)

project(QMLHttpRequestExamples VERSION 1.0.0 LANGUAGES CXX)

#
# Find QT packages
#
find_package(QT NAMES Qt5 Qt6)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Quick Gui)

qt_add_executable(QHRExamples main.cpp)

set_source_files_properties(PostExample.qml
    PROPERTIES
        QT_QML_SINGLETON_TYPE TRUE)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_add_qml_module(QHRExamples
        URI QHRExamples
        VERSION ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
        RESOURCE_PREFIX /qt/qml
        IMPORT_PATH "${CMAKE_BINARY_DIR}"
        QML_FILES
            Main.qml
            PostExample.qml
    )
    target_compile_definitions(QHRExamples PRIVATE QHR_EXAMPLE_IMPORT_PATH="${CMAKE_BINARY_DIR}")
    add_dependencies(QHRExamples QMLHttpRequestplugin)

    if(WIN32 AND NOT DEFINED CMAKE_RUNTIME_OUTPUT_DIRECTORY)
        # Keep the executable beside QMLHttpRequest.dll so the plugin can load it.
        set_target_properties(QHRExamples PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    endif()
else()

endif()

target_link_libraries(QHRExamples PRIVATE
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    QMLHttpRequest
)
