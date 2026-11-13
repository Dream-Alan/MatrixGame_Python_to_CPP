# =============================================================================
#  Makefile —— 线性代数小游戏 C++ 版（MinGW-w64 / g++）
# -----------------------------------------------------------------------------
#  用法：
#      mingw32-make            编译正式版本（GUI 子系统）
#      mingw32-make test       编译并运行全部自动化测试
#      mingw32-make test-json  只跑 JSON 模块的「与 Python 逐字节一致」测试
#      mingw32-make capture    编译界面自绘工具
#      mingw32-make clean      清理编译产物
#
#  只需要一个支持 C++17 的 g++，不依赖任何第三方库。
# =============================================================================

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -O2 -D_WIN32_WINNT=0x0601
INCLUDES  = -Iinclude
LDFLAGS   = -static -lgdi32 -luser32

OUTDIR = build

# 三个游戏模式与启动器共用的核心源文件
CORE = src/fraction.cpp \
       src/expr.cpp \
       src/matrix.cpp \
       src/textutil.cpp \
       src/help_texts.cpp \
       src/json.cpp \
       src/win32ui.cpp \
       src/matrixgrid.cpp \
       src/progress.cpp \
       src/gamebase.cpp \
       src/game_mode1.cpp \
       src/game_mode2.cpp \
       src/game_mode3.cpp \
       src/game_mode4.cpp

APP = $(OUTDIR)/LinearAlgebraGame.exe

.PHONY: all test test-json capture clean

all: $(APP)

$(APP): src/main.cpp src/launcher.cpp $(CORE) include/*.h
	@if not exist "$(OUTDIR)" mkdir "$(OUTDIR)"
	$(CXX) $(CXXFLAGS) $(INCLUDES) -municode -mwindows -o $@ \
	    src/main.cpp src/launcher.cpp $(CORE) $(LDFLAGS)
	@echo 编译完成: $@

# ---- 测试 ------------------------------------------------------------------
$(OUTDIR)/test_math.exe: tests/test_math.cpp src/fraction.cpp src/matrix.cpp
	@if not exist "$(OUTDIR)" mkdir "$(OUTDIR)"
	$(CXX) $(CXXFLAGS) $(INCLUDES) -o $@ tests/test_math.cpp src/fraction.cpp src/matrix.cpp $(LDFLAGS)

$(OUTDIR)/test_game.exe: tests/test_game.cpp $(CORE)
	@if not exist "$(OUTDIR)" mkdir "$(OUTDIR)"
	$(CXX) $(CXXFLAGS) $(INCLUDES) -o $@ tests/test_game.cpp $(CORE) $(LDFLAGS)

# JSON 模块的逐字节对照测试：C++ 输出与 Python 的 json 模块比较
# 需要先手动运行 python cpp/tests/compare_json.py（见 cpp/tests/test_json.cpp 顶部说明）
test-json: $(OUTDIR)/test_json.exe $(OUTDIR)/test_json_fuzz.exe
	@echo === JSON 序列化对照测试（C++ 侧）===
	$(OUTDIR)/test_json.exe
	@echo === 随机语料往返测试 ===
	python cpp/tests/gen_fuzz_json.py 300
	$(OUTDIR)/test_json_fuzz.exe
	@echo === 与 Python 的 json 模块逐字节比较 ===
	python cpp/tests/compare_json.py

$(OUTDIR)/test_json.exe: tests/test_json.cpp src/json.cpp
	@if not exist "$(OUTDIR)" mkdir "$(OUTDIR)"
	$(CXX) $(CXXFLAGS) $(INCLUDES) -o $@ tests/test_json.cpp src/json.cpp $(LDFLAGS)

$(OUTDIR)/test_json_fuzz.exe: tests/test_json_fuzz.cpp src/json.cpp
	@if not exist "$(OUTDIR)" mkdir "$(OUTDIR)"
	$(CXX) $(CXXFLAGS) $(INCLUDES) -o $@ tests/test_json_fuzz.cpp src/json.cpp $(LDFLAGS)

test: $(OUTDIR)/test_math.exe $(OUTDIR)/test_game.exe
	@echo === 数学内核与 Python 参照实现的对照测试 ===
	$(OUTDIR)/test_math.exe tests/math_vectors.txt
	@echo === 游戏逻辑测试 ===
	$(OUTDIR)/test_game.exe

# ---- 界面自绘（开发期目视检查）--------------------------------------------
capture: src/launcher.cpp $(CORE)
	@if not exist "$(OUTDIR)" mkdir "$(OUTDIR)"
	$(CXX) $(CXXFLAGS) $(INCLUDES) -municode -o $(OUTDIR)/capture_ui.exe \
	    tests/capture_ui.cpp src/launcher.cpp $(CORE) $(LDFLAGS)

clean:
	@if exist "$(OUTDIR)" rmdir /s /q "$(OUTDIR)"
	@echo 已清理 $(OUTDIR)
