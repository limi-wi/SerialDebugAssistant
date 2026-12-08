# ============================================================================
# Network 层 —— 通信协议后端
# ============================================================================
# Network 是纯逻辑层：只处理通信协议的收发、解析、状态管理，不包含任何 UI。
#
# 当前 Demo 版包含两个后端：
#   SerialBackend → 串口通信（QSerialPort）
#   UdpBackend    → UDP 通信（QUdpSocket）
#
# 每个后端都继承 Core::ModuleBase，实现统一的启动/停止/发送数据接口，
# 上层 UI 模块通过 ModuleBase 指针以多态方式操作任意后端。
#
# 编译产物：静态库 libNetwork.a
# 依赖：Core + Qt5::SerialPort + Qt5::Network
# ============================================================================

add_library(Network STATIC
    serialbackend.h     serialbackend.cpp
    udpbackend.h        udpbackend.cpp
    tcpbackend.h tcpbackend.cpp
    httpbackend.h httpbackend.cpp
    httpbackend.h httpbackend.cpp
    # 【新增】MQTT 协议后端（从 MQTT 工程并入，替换原来的注释占位文件）
    mqttbackend.h mqttbackend.cpp

)

# 头文件搜索路径
# 使用 CMAKE_CURRENT_SOURCE_DIR 让 Network 自己的 .cpp 能直接 include
# 当前目录下的头文件（如 "serialbackend.h"）。
# PUBLIC 让依赖 Network 的 UI 层也能找到这里的头文件。
target_include_directories(Network PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# 链接依赖
# PUBLIC 链接的三层含义：
#   1. Network 的 .cpp 能调用 Qt5::SerialPort 和 Qt5::Network 的 API
#   2. Network 的 .cpp 能调用 Core 的类（ModuleBase、SettingsManager 等）
#   3. 任何链接 Network 的 target（如 UI）自动获得这些依赖的访问权
#
# 注意链式传递：
#   UI → Network → Core → Qt5::Widgets
#   UI 只需 link Network，不需要重复 link Core 和 Qt5::Widgets，
#   CMake 会自动沿 PUBLIC 链向上传递。
target_link_libraries(Network PUBLIC
    Core                       # 使用 ModuleBase 基类 + SettingsManager
    Qt5::SerialPort            # QSerialPort、QSerialPortInfo
    Qt5::Network               # QUdpSocket、QHostAddress
)
