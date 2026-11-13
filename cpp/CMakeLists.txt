# =============================================================================
#  CMakeLists.txt —— 线性代数小游戏 C++ 版
# -----------------------------------------------------------------------------
#  用法：
#      cmake -S . -B build-cmake -G "MinGW Makefiles"
#      cmake --build build-cmake
#
#  不依赖任何第三方库，只需要 C++17 编译器与 Windows SDK（user32 / gdi32）。
# =============================================================================
cmake_minimum_required(VERSION 3.15)
project(LinearAlgebraGame CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT WIN32)
    message(FATAL_ERROR "本工程使用 Win32 API 实现界面，只能在 Windows 上构建。")
endif()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# ---- 与界面、游戏无关的纯逻辑，单独成库，便于测试复用 ----------------------
add_library(lag_core STATIC
    src/fraction.cpp
    src/matrix.cpp
    src/textutil.cpp
    src/expr.cpp
    src/help_texts.cpp
    src/json.cpp
    src/win32ui.cpp
    src/matrixgrid.cpp
    src/progress.cpp
    src/gamebase.cpp
    src/game_mode1.cpp
    src/game_mode2.cpp
    src/game_mode3.cpp
    src/game_mode4.cpp
)
target_include_directories(lag_core PUBLIC include)
target_compile_definitions(lag_core PUBLIC _WIN32_WINNT=0x0601)
target_link_libraries(lag_core PUBLIC gdi32 user32)

# ---- 正式程序（GUI 子系统，入口 wWinMain）---------------------------------
add_executable(LinearAlgebraGame WIN32 src/main.cpp src/launcher.cpp)
target_link_libraries(LinearAlgebraGame PRIVATE lag_core)
# -municode：让 MinGW 使用 wWinMain 而不是 WinMain
if(MINGW)
    target_link_options(LinearAlgebraGame PRIVATE -municode -static)
    target_link_options(lag_core PRIVATE -static)
endif()

# ---- 测试 ------------------------------------------------------------------
add_executable(test_math tests/test_math.cpp src/fraction.cpp src/matrix.cpp)
target_include_directories(test_math PRIVATE include)
target_link_libraries(test_math PRIVATE gdi32 user32)

add_executable(test_game tests/test_game.cpp)
target_link_libraries(test_game PRIVATE lag_core)

# JSON 模块的对照测试（与 Python 的 json 模块逐字节比较）
# 注意：完整比对需要先手动运行 python tests/compare_json.py 生成 Python 侧输出。
add_executable(test_json tests/test_json.cpp src/json.cpp)
target_include_directories(test_json PRIVATE include)

add_executable(test_json_fuzz tests/test_json_fuzz.cpp src/json.cpp)
target_include_directories(test_json_fuzz PRIVATE include)

enable_testing()
add_test(NAME math_parity
         COMMAND test_math ${CMAKE_CURRENT_SOURCE_DIR}/tests/math_vectors.txt)
add_test(NAME game_logic COMMAND test_game)
add_test(NAME json_serialize COMMAND test_json)

# 界面自绘工具（开发期目视检查，可选）
add_executable(capture_ui tests/capture_ui.cpp src/launcher.cpp)
target_link_libraries(capture_ui PRIVATE lag_core)
if(MINGW)
    target_link_options(capture_ui PRIVATE -municode -static)
endif()
