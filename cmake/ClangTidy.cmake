
function(setupClangTidy target)
    if (NOT ENABLE_CLANG_TIDY)
        return()
    endif()

    find_program(CLANG_TIDY_EXE
        NAMES clang-tidy
        REQUIRED
    )

    message(STATUS "Enable Clang Tidy for " ${target})
    set_property(
        TARGET ${target}
        PROPERTY CXX_CLANG_TIDY
        "${CLANG_TIDY_EXE}"
    )
endfunction()
