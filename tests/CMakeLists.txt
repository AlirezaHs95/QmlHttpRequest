find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Qml Core Network Test)

add_subdirectory(googletest/)
# set(gtest_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/googletest/googletest)
#    set(gmock_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/googletest/googlemock)
#    add_library(googletest OBJECT
#        ${gtest_SOURCE_DIR}/src/gtest-all.cc
#        ${gmock_SOURCE_DIR}/src/gmock-all.cc
#    )
#    target_include_directories(googletest PRIVATE
#        ${gtest_SOURCE_DIR}
#        ${gtest_SOURCE_DIR}/include
#        ${gmock_SOURCE_DIR}
#        ${gmock_SOURCE_DIR}/include
#    )

enable_testing()

function(add_new_gtest testname)
    if (ARGC GREATER 1)
        add_executable(${testname}
            ${ARGN}
        )
        add_test(NAME "test_${testname}" COMMAND ${testname})

        add_compile_definitions(QHR_TEST)
        target_link_libraries(${testname} PRIVATE
            Qt${QT_VERSION_MAJOR}::Qml
            Qt${QT_VERSION_MAJOR}::Core
            Qt${QT_VERSION_MAJOR}::Test
            Qt${QT_VERSION_MAJOR}::Network
            gtest
            gmock
            QMLHttpRequest
        )
        message(STATUS "dir: " ${CMAKE_BINARY_DIR}/QMLHttpRequest/)
        target_link_directories(${testname} PRIVATE
            ${CMAKE_BINARY_DIR}
            ${CMAKE_BINARY_DIR}/QMLHttpRequest/
        )
        target_include_directories(${testname} PRIVATE ../src)
    else()
        message(FATAL_ERROR "add_test_executable needs a test name and at "
            "least one source")
    endif()
endfunction()

# Set a varibable holding mocks headers, to easily add them in different tests
set(MOCKS_HEADERS
)

set(TEST_FILES
    tst_request.cpp
    tst_qmlhttprequest.cpp
)

foreach(TEST_FILE IN LISTS TEST_FILES)
    string(REPLACE ".cpp" "" TEST_NAME ${TEST_FILE})
    string(REPLACE "tst" "test" TEST_NAME ${TEST_NAME})
    add_new_gtest(${TEST_NAME}
        ${TEST_FILE}
    )
endforeach()


