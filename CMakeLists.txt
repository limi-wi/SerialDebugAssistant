# ============================================================================
# Demo 根 CMake 配置 —— 新员工（内部资料）
# ============================================================================
# 本文件是 CMake 工程的入口，负责：
#   1. 声明 CMake 最低版本和项目信息
#   2. 设置全局编译选项（C++ 标准、Qt 自动化宏）
#   3. 查找 Qt5 依赖库
#   4. 按依赖顺序引入子目录
#
# 依赖链（垂直分层，单向无环）：
#
#       App.exe                  ← 可执行文件，组装一切
#          │
#       UI.lib                   ← 界面层：.ui 文件 + QML + 控件逻辑
#          │
#       Network.lib              ← 通信层：纯协议逻辑，不依赖 UI
#          │
#       Core.lib                 ← 基础层：ModuleBase + 通用控件 + 配置管理
#
# 编译隔离的好处：
#   改 serialbackend.cpp → 只重编 Network.lib → 重新链接 App.exe
#   改 modulebase.h      → 重编 Core + Network + UI → 链接 App.exe
#   改 mainwindow.cpp    → 只重编 App.exe（最快）
# ============================================================================

# ---- CMake 最低版本 ----
# cmake_minimum_required 做两件事：
#   1. 检查当前 CMake 版本是否满足要求，不满足则报错并停止
#   2. 将该版本号的"策略（Policies）"应用到当前工程，保证跨版本行为一致
cmake_minimum_required(VERSION 3.21)

# ---- 项目声明 ----
# project() 定义工程名、版本、描述、语言。
# 执行后会创建 PROJECT_NAME / PROJECT_VERSION 等变量供后续使用。
project(SDA_Demo
    VERSION 1.0.0
    DESCRIPTION "SDA 新员工培训 Demo — Serial + UDP only"
    LANGUAGES CXX                    # CXX = C++，不写则默认 C 和 C++
)

# ---- C++ 标准 ----
# C++17 提供了 if constexpr、structured bindings、string_view 等特性。
# CXX_STANDARD_REQUIRED ON 表示如果编译器不支持 C++17 则直接报错，
# 而不是悄悄降级到低版本标准。
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- Qt 三大自动化宏 ----
# 这三个开关是 CMake 为 Qt 提供的"自动档"，省去手动运行 MOC/UIC/RCC 的麻烦。
# 如果不开启，需要手动为每个 Q_OBJECT 类写 qt_wrap_cpp() 等命令。
#
# AUTOMOC — Meta-Object Compiler 自动化
#   扫描头文件中的 Q_OBJECT 宏，自动生成 moc_*.cpp（元对象代码）。
#   信号和槽、Q_PROPERTY、Q_INVOKABLE 都依赖 MOC 生成的代码才能工作。
#
# AUTORCC — Resource Compiler 自动化
#   扫描 .qrc 资源文件（Qt Resource Collection），自动调用 rcc 编译资源到
#   C++ 静态数组，然后链接进二进制。QML 文件、QSS 样式、SVG 图标通常通过
#   QRC 嵌入可执行文件，避免运行时找不到外部文件。
#
# AUTOUIC — User Interface Compiler 自动化
#   扫描 .ui 界面文件（Qt Designer 的可视化编辑产物，XML 格式），
#   自动调用 uic 生成 ui_*.h 头文件。C++ 代码里 #include "ui_xxx.h"
#   然后调用 Ui::ClassName::setupUi(this) 即可构建界面。
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# ---- 查找 Qt5 ----
# find_package 去 CMAKE_PREFIX_PATH 指定的路径下找 Qt5 的 CMake 配置文件。
# REQUIRED  → 找不到就报错停止
# COMPONENTS → 只导入我们用到的模块（减少不必要依赖，加快 configure）
find_package(Qt5 REQUIRED COMPONENTS
    Core              # Qt 核心：QObject、QString、QTimer、事件循环等
    Widgets           # 桌面控件：QMainWindow、QPushButton、QComboBox 等
    SerialPort        # 串口通信：QSerialPort、QSerialPortInfo
    Network           # 网络通信：QUdpSocket、QTcpSocket 等
    OpenGL            # OpenGL 渲染窗口（Qt5 中对应 Qt5::OpenGL）
    QuickWidgets      # 在 QWidget 窗口中嵌入 QML 界面
    PrintSupport      # 【图表模块】QCustomPlot 的 savePdf() 导出 PDF 依赖 Qt5::PrintSupport
)

# ---- 子目录（严格按依赖顺序） ----
# add_subdirectory() 告诉 CMake "去这个目录找 CMakeLists.txt 并处理它"。
# 顺序非常重要：必须先定义被依赖的 target，后面的 target 才能引用它。
# 这里 Core（无依赖）→ Network（依赖 Core）→ UI（依赖 Network+Core）
# → App（依赖以上全部）。
add_subdirectory(src/core)          # 1. 基础层 —— 无依赖
add_subdirectory(src/network)       # 2. 通信层 —— 只依赖 Core
add_subdirectory(src/ui)            # 3. 界面层 —— 依赖 Core + Network
add_subdirectory(src/app)           # 4. 可执行文件 —— 依赖以上全部
