#ifndef SETTINGSMANAGER_H
#define SETTINGSMANAGER_H

/**
 * @file    settingsmanager.h
 * @brief   [练习1] 持久化存储 — 用 QSettings 保存/恢复用户配置
 *
 * ==================== 新员工练习题 ====================
 *
 * 【任务】
 *   实现 SettingsManager 单例类，用 QSettings 持久化以下数据：
 *     - 窗口大小和位置 (QByteArray: saveGeometry/restoreGeometry)
 *     - 窗口状态 (QByteArray: saveState/restoreState)
 *     - 当前主题 (int: Day=0 / Night=1)
 *     - 当前语言 (int: Chinese=0 / English=1 / Japanese=2)
 *     - 串口最后使用的端口和波特率
 *     - UDP 最后绑定的端口
 *
 * 【要求】
 *   1. 单例模式：static SettingsManager* instance()
 *   2. 每个属性有 getter/setter，setter 内部调用 QSettings::setValue()
 *   3. 数据保存在 settings.ini（QSettings 默认路径）
 *   4. 参考：https://doc.qt.io/qt-6/qsettings.html
 *
 * 【提示】
 *   单例实现模板：
 *     class SettingsManager {
 *     public:
 *         static SettingsManager* instance() {
 *             static SettingsManager s;
 *             return &s;
 *         }
 *     private:
 *         SettingsManager() : m_settings("SDA_Demo", "SDA_Demo") {}
 *         QSettings m_settings;
 *     };
 */

#include <QObject>
#include <QSettings>
#include <QByteArray>
#include <QString>

class SettingsManager : public QObject
{
    Q_OBJECT

public:
    static SettingsManager* instance() {
        static SettingsManager s;
        return &s;
    }

    // TODO[练习1]: 实现以下 getter/setter
    // 每个 setter 必须调用 m_settings.setValue() 保存到磁盘
    // 每个 getter 必须调用 m_settings.value() 从磁盘读取

    QByteArray windowGeometry() const { return m_settings.value("Window/Geometry").toByteArray(); }
    void setWindowGeometry(const QByteArray &geo) { m_settings.setValue("Window/Geometry", geo); }

    QByteArray windowState() const { return m_settings.value("Window/State").toByteArray(); }
    void setWindowState(const QByteArray &state) { m_settings.setValue("Window/State", state); }

    int theme() const { return m_settings.value("Appearance/Theme", 0).toInt(); }
    void setTheme(int t) { m_settings.setValue("Appearance/Theme", t); }

    int language() const { return m_settings.value("Appearance/Language", 0).toInt(); }
    void setLanguage(int l) { m_settings.setValue("Appearance/Language", l); }

    // 串口配置
    QString lastSerialPort() const { return m_settings.value("Serial/LastPort").toString(); }
    void setLastSerialPort(const QString &port) { m_settings.setValue("Serial/LastPort", port); }

    int lastBaudRate() const { return m_settings.value("Serial/LastBaudRate", 115200).toInt(); }
    void setLastBaudRate(int baud) { m_settings.setValue("Serial/LastBaudRate", baud); }

    // UDP 配置
    int lastUdpPort() const { return m_settings.value("UDP/LastPort", 5000).toInt(); }
    void setLastUdpPort(int port) { m_settings.setValue("UDP/LastPort", port); }

    // 通用 setValue / value（UDP 等模块直接使用）
    void setValue(const QString &key, const QVariant &value) { m_settings.setValue(key, value); }
    QVariant value(const QString &key, const QVariant &defaultValue = QVariant()) const { return m_settings.value(key, defaultValue); }

    // TODO[练习1]: 扩展更多 getter/setter

private:
    SettingsManager() : m_settings("SDA_Demo", "SDA_Demo") {}
    QSettings m_settings;
};

#endif // SETTINGSMANAGER_H
