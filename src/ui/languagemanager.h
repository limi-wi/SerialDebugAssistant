#ifndef LANGUAGEMANAGER_H
#define LANGUAGEMANAGER_H

#include <QObject>
#include <QTranslator>
#include <QStringList>

/**
 * @brief 语言管理器（UI 层）—— 多语言国际化切换
 *
 * ==================== 教学要点：Qt 国际化（i18n）完整机制 ====================
 *
 * Qt 的国际化基于三个核心概念：
 *
 *   1. tr() 函数 — 代码中包裹所有用户可见字符串
 *      m_sendBtn->setText(tr("Send"));
 *      tr() 是 QObject 的静态方法，上下文自动使用所在类名。
 *
 *   2. .ts 翻译源文件 — XML 格式，人工或 Qt Linguist 编辑
 *      <message>
 *        <source>Send</source>
 *        <translation>发送</translation>
 *      </message>
 *
 *   3. .qm 二进制文件 — lrelease 工具从 .ts 编译生成
 *      QTranslator 在运行时加载 .qm 并安装到 QApplication
 *
 * 数据流：
 *   源码 tr("Send") → .ts 翻译 → lrelease 编译 → .qm 二进制
 *   → QTranslator::load() → qApp->installTranslator()
 *   → Qt 自动替换所有 tr() 返回值
 *
 * ==================== 关键设计决策 ====================
 *
 * 三种语言都加载翻译器（包括中文）——因为源码是英文。
 * 不加载中文翻译器时，界面会显示英文原文，而不是中文。
 *
 * 这个 Bug 最初被遗漏了——默认语言是 Chinese，但 setLanguage(Chinese)
 * 直接 return（因为 m_lang == lang），翻译器未加载，界面显示英文。
 * 修复：只有在"同语言且翻译器已加载"时才跳过。
 *
 * ==================== 与 QEvent::LanguageChange 的关系 ====================
 *
 * installTranslator() 后，Qt 自动向所有顶层窗口发送 LanguageChange 事件。
 * MainWindow 重写 changeEvent() 接收这个事件，调用 retranslateUi() 刷新 UI。
 * 详见 MainWindow::changeEvent() 的实现。
 *
 * ==================== 使用示例 ====================
 *
 *   // 切换到中文
 *   LanguageManager::instance()->setLanguage(LanguageManager::Chinese);
 *
 *   // 获取语言名列表（"中文", "English", "日本語"）
 *   QStringList names = LanguageManager::availableLanguageNames();
 */
class LanguageManager : public QObject
{
    Q_OBJECT
public:
    /** @brief 支持的语言枚举 */
    enum Language { Chinese, English, Japanese };

    /** @brief 获取全局唯一实例（单例模式） */
    static LanguageManager *instance();

    /** @brief 返回语言名的显示文本列表（"中文", "English", "日本語"） */
    static QStringList availableLanguageNames();

    Language currentLanguage() const { return m_lang; }

    /** @brief 切换语言
     *
     *  1. 移除旧的 QTranslator（恢复英文原文）
     *  2. 加载新的 .qm 翻译文件（从 QRC 资源系统）
     *  3. 安装新 QTranslator 到 QApplication
     *  4. Qt 自动发送 LanguageChange 事件，触发 UI 刷新
     */
    void setLanguage(Language lang);

signals:
    /** @brief 语言切换信号 */
    void languageChanged(Language lang);

private:
    explicit LanguageManager(QObject *parent = nullptr);

    /** @brief 根据语言枚举返回 .qm 文件名（如 "app_zh_CN.qm"） */
    QString qmFile(Language lang) const;

    Language     m_lang       = Chinese;       // 默认中文
    QTranslator *m_translator = nullptr;       // Qt 翻译器实例
};

#endif // LANGUAGEMANAGER_H
