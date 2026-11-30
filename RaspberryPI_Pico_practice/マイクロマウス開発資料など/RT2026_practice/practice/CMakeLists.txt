# 練習の8問の、答えの例をビルドします（Raspberry Pi Pico）。q1.uf2 〜 q8.uf2 ができます。
# 自分で書くときは、mini_menu のプロジェクト（または、VS Code の拡張機能で作った新しいプロジェクト）の
# main.c を、自分のコードに書き換えて、ビルドします。
cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico CACHE STRING "Board type")

include(pico_sdk_import.cmake)

project(practice C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

foreach(q q1 q2 q3 q4 q5 q6 q7 q8)
    add_executable(${q} ${q}.c)
    target_compile_options(${q} PRIVATE -Wall)
    target_link_libraries(${q} pico_stdlib)
    pico_enable_stdio_usb(${q} 1)
    pico_enable_stdio_uart(${q} 0)
    pico_add_extra_outputs(${q})
endforeach()
