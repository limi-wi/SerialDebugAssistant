# ============================================================================
# App 层 —— 可执行文件
# ============================================================================
# App 是最终的组装层，负责：
#   1. 创建 QApplication 事件循环（main.cpp）
#   2. 创建主窗口，将各 UI 模块布局到标签页中（MainWindow）
#   3. 协调各模块的生命周期（启动/停止/关闭）
#
# 编译产物：App.exe（Windows）或 App（Linux/macOS）
# ============================================================================

# ---- 创建可执行文件 ----
# add_executable 和 add_library 的区别：
#   add_library    → 生成 .a / .lib 库文件，不能直接运行
#   add_executable → 生成 .exe / 可执行文件，操作系统可以直接启动
#
# 一个 CMake 工程可以有多个 executable（如 server + client），
# 但本 Demo 只有一个。
add_executable(App
    main.cpp                       # 程序入口：QApplication + 启动主窗口
    mainwindow.h    mainwindow.cpp # 主窗口：标签页容器，管理各通信模块
)

# 头文件搜索路径
# 这里用 PRIVATE 而非 PUBLIC，因为 App 是最终端，没有其他 target 依赖它。
# PRIVATE 表示只有 App 自己能 include 当前目录。
target_include_directories(App PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# ---- 链接一切 ----
# PRIVATE 链接 UI，UI 通过 PUBLIC 链自动带上 Network、Core、所有 Qt 模块。
#
# PUBLIC vs PRIVATE 总结：
#   PUBLIC   — 传递给下游（库链接库时用，让使用者也拿到头文件路径和依赖）
#   PRIVATE  — 自己用即可（最终可执行文件用，或者内部实现细节不对外暴露）
#
# 本 Demo 的链接传递链：
#   App.exe ← UI.lib ← Network.lib ← Core.lib ← Qt5::Widgets
#               ↖ Qt5::OpenGLWidgets    ↖ Qt5::SerialPort
#                   Qt5::QuickWidgets       Qt5::Network
#
# 最终 App.exe 只需 link UI，所有依赖自动递归链接。
target_link_libraries(App PRIVATE UI)
