find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test)

add_subdirectory(googletest EXCLUDE_FROM_ALL)
enable_testing()

add_executable(TestQMLHttpRequest
    main.cpp
    tst_http_request.cpp
    tst_qml_http_request.cpp
)
target_link_libraries(TestQMLHttpRequest PRIVATE
    QMLHttpRequest
    Qt${QT_VERSION_MAJOR}::Test
    GTest::gmock
)

add_test(NAME TestQMLHttpRequest COMMAND TestQMLHttpRequest)
target_compile_definitions(TestQMLHttpRequest PRIVATE QHR_TEST_IMPORT_PATH="${CMAKE_BINARY_DIR}")
if(TARGET QMLHttpRequestplugin)
    add_dependencies(TestQMLHttpRequest QMLHttpRequestplugin)
endif()
