# Warning flags shared by every project target.
#
# AUTODIFF_WARNINGS_AS_ERRORS is defined in the root CMakeLists.txt. Keeping it
# opt-in lets local experiments compile with warnings while CI can enforce them.

function(autodiff_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
        if(AUTODIFF_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wshadow
        )
        if(AUTODIFF_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()
