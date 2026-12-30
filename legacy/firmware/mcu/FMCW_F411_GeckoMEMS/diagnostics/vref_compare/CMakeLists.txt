cmake_minimum_required(VERSION 3.20)
project(F411_Vref_Overlay_App_Tests LANGUAGES C)
enable_testing()
foreach(variant IN ITEMS quiet repeat)
    string(TOUPPER "${variant}" upper_variant)
    set(variant_root "${VREF_${upper_variant}_ROOT}")
    if(NOT EXISTS "${variant_root}/Core/Src/app.c")
        message(FATAL_ERROR "Set VREF_${upper_variant}_ROOT to a prepared diagnostic tree")
    endif()
    add_executable(vref_${variant}_app_test vref_app_test.c
        "${variant_root}/Core/Src/app.c"
        "${variant_root}/Core/Src/uart_console.c"
        "${variant_root}/Core/Src/console_queue.c"
        "${variant_root}/Core/Src/scan_controller.c"
        "${variant_root}/Core/Src/board_profile.c"
        "${variant_root}/Core/Src/scan_commands.c")
    target_include_directories(vref_${variant}_app_test PRIVATE
        "${variant_root}/tests/support" "${variant_root}/Core/Inc")
    target_compile_features(vref_${variant}_app_test PRIVATE c_std_11)
    target_compile_definitions(vref_${variant}_app_test PRIVATE BOARD_MEMS_SLOW_TEST=0)
    if(MSVC)
        target_compile_options(vref_${variant}_app_test PRIVATE /W4 /WX)
    else()
        target_compile_options(vref_${variant}_app_test PRIVATE -Wall -Wextra -Werror)
    endif()
    add_test(NAME f411_vref_${variant}_app COMMAND vref_${variant}_app_test)
endforeach()
