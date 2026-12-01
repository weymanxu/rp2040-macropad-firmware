# Laptop tests: builds the hardware-independent parts of the firmware with your
# normal computer's compiler and runs them. No board needed.
#
#   cmake -S tests -B build-tests
#   cmake --build build-tests
#   ctest --test-dir build-tests --output-on-failure      (or run the run_tests program)
cmake_minimum_required(VERSION 3.13)
project(macropad_tests CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SRC ${CMAKE_CURRENT_LIST_DIR}/../src)

add_executable(run_tests
    test_main.cpp
    test_debouncer.cpp
    test_hid_report.cpp
    test_settings.cpp
    test_stats.cpp
    test_console.cpp
    ${SRC}/debouncer.cpp
    ${SRC}/hid_report.cpp
    ${SRC}/settings.cpp
    ${SRC}/stats.cpp
    ${SRC}/console.cpp
)
target_include_directories(run_tests PRIVATE ${SRC})

if(MSVC)
    target_compile_options(run_tests PRIVATE /W4)
else()
    target_compile_options(run_tests PRIVATE -Wall -Wextra -Werror)
    # Sanitizers catch out-of-bounds reads/writes and undefined behaviour.
    # Not available with MinGW on Windows, so only on Linux/macOS.
    if(NOT WIN32)
        target_compile_options(run_tests PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(run_tests PRIVATE -fsanitize=address,undefined)
    endif()
endif()

enable_testing()
add_test(NAME firmware_logic COMMAND run_tests)
