# いちばん小さい「シリアルで動かす動作確認メニュー」（Raspberry Pi Pico）
# VS Code の Raspberry Pi Pico 拡張機能で新しいプロジェクトを作った場合は、
# 拡張機能が作った CMakeLists.txt をそのまま使い、main.c だけを入れ替えても動きます
# （「Console over USB」にチェックを入れて作ります）。
cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico CACHE STRING "Board type")

include(pico_sdk_import.cmake)

project(mini_menu C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable(mini_menu main.c)

target_compile_options(mini_menu PRIVATE -Wall)

target_link_libraries(mini_menu pico_stdlib)

# printf と getchar を、USBシリアルにつなぎます
pico_enable_stdio_usb(mini_menu 1)
pico_enable_stdio_uart(mini_menu 0)

pico_add_extra_outputs(mini_menu)
