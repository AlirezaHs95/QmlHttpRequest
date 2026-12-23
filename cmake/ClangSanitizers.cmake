
function(enableClangSanitizers target)
    if (NOT ENABLE_SANITIZERS)
        return()
    endif()

    if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        message(STATUS "Enabling sanitizers for ${target}")

        target_compile_options(${target} PRIVATE
            -fsanitize=undefined
            -fno-omit-frame-pointer
        )

        target_link_options(${target} PRIVATE
            -fsanitize=undefined
        )
    endif()
endfunction()
