# ============================================================================
# MinGW 64-bit 工具链文件
#
# 此文件告诉 CMake 使用 MinGW GCC 编译器，而不是 MSVC 的 cl.exe。
# CMakePresets.json 中已引用此文件，Qt Creator 打开项目时会自动使用。
#
# 如果你需要更换编译器，修改下面两个路径即可。
# ============================================================================

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

# ---- 指定 C 和 C++ 编译器 ----
set(CMAKE_C_COMPILER    "C:/Qt/Tools/mingw810_64/bin/gcc.exe"   CACHE FILEPATH "GCC C compiler")
set(CMAKE_CXX_COMPILER  "C:/Qt/Tools/mingw810_64/bin/g++.exe"   CACHE FILEPATH "GCC C++ compiler")

# ---- 指定链接器和归档工具 ----
set(CMAKE_AR            "C:/Qt/Tools/mingw810_64/bin/ar.exe"    CACHE FILEPATH "Archiver")
set(CMAKE_RANLIB        "C:/Qt/Tools/mingw810_64/bin/ranlib.exe" CACHE FILEPATH "Ranlib")

# ---- 构建工具 ----
set(CMAKE_MAKE_PROGRAM  "C:/Qt/Tools/Ninja/ninja.exe"            CACHE FILEPATH "Ninja build tool")
