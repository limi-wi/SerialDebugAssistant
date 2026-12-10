# ============================================================================
# UI 层 —— 界面模块
# ============================================================================
# UI 层是用户直接看到和操作的部分，负责：
#   1. 用 Qt Designer 设计 .ui 布局文件（serialconfig.ui、udpconfig.ui）
#   2. 用 C++ 编写控件交互逻辑（SerialModule、UdpModule）
#   3. 用 QSS（Qt Style Sheet）实现主题换肤（日间/夜间模式）
#   4. 用 QRC 管理资源文件（图标、QML、样式表）
#
# 每个 UI 模块对应一个通信协议：
#   SerialModule → 串口配置界面 + 收发面板
#   UdpModule    → UDP 配置界面 + 收发面板
#
# ThemeManager 负责在运行时切换全局 QSS 样式表。
#
# 编译产物：静态库 libUI.a
# ============================================================================

add_library(UI STATIC
    serialmodule.h      serialmodule.cpp       # 串口界面模块
    udpmodule.h         udpmodule.cpp          # UDP 界面模块
    thememanager.h      thememanager.cpp        # 主题管理器（日间/夜间）
    # 【图表模块依赖】LanguageManager：图表在语言切换时要刷新 QML 配置栏文字。
    # demo 原先只有 languagemanager.h（练习2 的头文件），缺 .cpp 实现，
    # 链接时会报 undefined reference to LanguageManager::instance()，
    # 因此把 demo002 里已验证的实现一并复制过来（头文件两边完全相同）。
    languagemanager.h   languagemanager.cpp      # 语言管理器（中/英/日）
    serialconfig.ui                            # 串口配置对话框（Qt Designer 编辑）
    resources/resources.qrc                    # 公共资源：图标、QSS 样式表
    udp.qrc
    tcpmodule.h tcpmodule.cpp
    httpmodule.h httpmodule.cpp                                    # UDP 模块专用 QML 资源
    # 【新增】MQTT 模块：桥接层（来自 MQTT 工程，QML 已并入 udp.qrc）
    mqttmodule.h mqttmodule.cpp
    # 【图表模块】ChartModule + QCustomPlot 2.1.0（单文件绘图库，来自 demo002）
    #   chartmodule.*    → 图表界面模块：QML 配置栏 + 24 色曲线 + 鼠标追踪 + 导出
    #   qcustomplot.*    → 第三方绘图库源码（约 1.3MB .cpp + 300KB .h），必须一起编译
    #                      少了它链接时会报 QCPGraph/QCustomPlot 未定义符号
    chartmodule.h chartmodule.cpp
    qcustomplot.h qcustomplot.cpp
)

# 头文件搜索路径
target_include_directories(UI PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# 链接依赖
# UI 需要：
#   Network  → 创建和管理通信后端（SerialBackend、UdpBackend）
#   Qt5::OpenGL       → QCustomPlot 绘图内部使用 OpenGL 加速
#   Qt5::PrintSupport → 【图表模块】QCustomPlot 导出 PDF 需要（savePdf 内部用 QPrinter）
#   Qt5::QuickWidgets → 在 QWidget 中嵌入 QML 界面（如 UDP / Chart 的配置栏）
#
# 注意：这里没有显式写 Core，因为 Network 已经 PUBLIC 链接了 Core，
# CMake 会自动传递。
target_link_libraries(UI PUBLIC
    Network                      # 通过 ModuleBase 接口操作通信后端
    Qt5::OpenGL           # OpenGL 渲染支持
    Qt5::QuickWidgets            # QWidget 中嵌入 QML
    Qt5::PrintSupport            # 【图表模块】PDF 导出（资料 4.2 / 5.7）
)
