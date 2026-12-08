# ============================================================================
# Core 层 —— 基础库
# ============================================================================
# Core 是整个项目的最底层，不依赖任何项目内模块，只依赖 Qt。
# 所有上层模块（Network、UI、App）都直接或间接依赖 Core。
#
# Core 提供三类基础设施：
#   ModuleBase   → 所有通信模块的抽象基类，定义统一的启动/停止/收发接口
#   CommonWidgets → 通用控件工厂（创建按钮、指示灯、串口列表等）
#   SettingsManager → 应用配置的持久化读写（使用 QSettings）
#
# 编译产物：静态库 libCore.a（Windows 上可能是 Core.lib）
# ============================================================================

# ---- 创建静态库 ----
# add_library(<名字> STATIC <源文件...>)
# STATIC  → 编译成 .a / .lib 静态库，链接时会被合并到可执行文件中
# SHARED  → 编译成 .so / .dll 动态库，运行时加载（本工程不用）
#
# 头文件写在这里不是必须的（编译不需要 .h），但写上 IDE 才能正确显示文件树。
add_library(Core STATIC
    modulebase.h        modulebase.cpp
    commonwidgets.h     commonwidgets.cpp
    settingsmanager.h   settingsmanager.cpp
)

# ---- 头文件搜索路径 ----
# target_include_directories 告诉编译器"去这个目录找 #include 的头文件"。
#
# CMAKE_CURRENT_SOURCE_DIR 是 CMake 内置变量，始终指向当前 CMakeLists.txt
# 所在的目录（即 src/core/）。这样做的好处是路径不硬编码，移动目录后不用改。
#
# PUBLIC 关键字表示"自己需要，依赖者也继承"：
#   - Core 自己的 .cpp 能 #include "modulebase.h"（不加 src/core/ 前缀）
#   - 依赖 Core 的 Network 也能直接 #include "modulebase.h"
#
# 三种可见性对比：
#   PRIVATE   — 只有 Core 自己能 include，Network 看不到
#   INTERFACE — Core 自己不需要，但依赖者需要（纯头文件库常用）
#   PUBLIC    — Core 需要 + 依赖者也继承（最常用）
target_include_directories(Core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# ---- 链接 Qt 库 ----
# target_link_libraries 将 Core 链接到 Qt5::Widgets。
# PUBLIC 意味着：谁链接 Core，谁就自动获得 Qt5::Widgets 的访问权。
# 注意：只链接真正需要的模块——Core 只用到了 QWidget 相关类，
# 不需要 SerialPort 或 Network。
target_link_libraries(Core PUBLIC
    Qt5::Widgets
)
