/**
 * @file    languagemanager.cpp
 * @brief   语言管理器实现 — 加载 .qm 翻译文件、切换界面语言
 *
 * ==================== 小白课堂：Qt 国际化(i18n)是怎么工作的？ ====================
 *
 *   Qt 的翻译流程分三步：
 *     1. 写代码时用 tr("中文原文") 包住所有需要翻译的文字
 *     2. 用 lupdate/lrelease 工具生成 .qm 二进制翻译文件（本项目已生成好）
 *     3. 运行时用 QTranslator 加载 .qm，并安装到应用程序上
 *
 *   安装翻译器后，程序里所有 tr("...") 都会自动显示成对应语言，
 *   不需要逐个控件去改文字 —— 这就是 Qt 国际化机制的强大之处。
 *
 * 【本类的工作】
 *   - 单例：全程序只有一个语言管理器，任何地方都能通过 instance() 拿到
 *   - 记住当前语言，并保存到 SettingsManager（下次启动自动恢复）
 *   - 切换时：卸载旧翻译器 → 加载新翻译器 → 安装 → 发信号通知界面刷新
 */

#include "languagemanager.h"
#include "settingsmanager.h"

#include <QApplication>
#include <QTranslator>

// ============================================================================
// instance() — 获取全局唯一的 LanguageManager 实例
//
// 【什么是"懒汉式单例"？】
//   static LanguageManager self;  这一行只在第一次调用时执行，
//   之后每次调用都返回同一个对象。好处：
//     - 不用手动 new / delete
//     - 保证全程序只有一份状态（语言设置不会各处不一致）
// ============================================================================
LanguageManager *LanguageManager::instance()
{
    static LanguageManager self;
    return &self;
}

// ============================================================================
// 构造函数：从配置文件恢复上次的语言，并创建翻译器对象
// static_cast<Language>(int) 把配置文件里读出的整数转成枚举类型
// ============================================================================
LanguageManager::LanguageManager(QObject *parent)
    : QObject(parent)
    , m_lang(static_cast<Language>(SettingsManager::instance()->language()))
    , m_translator(new QTranslator(this))
{
}

// ============================================================================
// availableLanguageNames() — 给 UI 下拉框显示的语言名称列表
// ============================================================================
QStringList LanguageManager::availableLanguageNames()
{
    return QStringList() << QStringLiteral("中文")
                         << QStringLiteral("English")
                         << QStringLiteral("日本語");
}

// ============================================================================
// qmFile() — 根据语言枚举返回对应的 .qm 资源路径
//
// 【":/translations/..." 前缀是什么意思？】
//   ":" 开头表示 Qt 资源系统里的路径，文件已经被 .qrc 编译进 exe 里了。
//   好处：发布程序时不用额外带一堆 .qm 文件，也不会被用户误删。
// ============================================================================
QString LanguageManager::qmFile(Language lang) const
{
    switch (lang) {
    case Chinese:  return QStringLiteral(":/translations/app_zh_CN.qm");
    case English:  return QStringLiteral(":/translations/app_en_US.qm");
    case Japanese: return QStringLiteral(":/translations/app_ja_JP.qm");
    }
    return QString();  // 未知枚举值：返回空串，load() 会失败并走降级逻辑
}

// ============================================================================
// setLanguage() — 切换界面语言
//
// 完整流程：
//   ① 如果语言没变且翻译器已经加载过 → 什么都不做（避免重复刷新）
//   ② 从应用程序里卸载旧翻译器
//   ③ 加载新 .qm 文件
//   ④ 安装新翻译器 → 之后所有 tr() 自动用新语言
//   ⑤ 保存设置 + 发出 languageChanged 信号 → 各模块 retranslateUi() 刷新文字
//
// 【为什么要判断 m_translator->isEmpty()？】
//   程序刚启动时 m_lang 默认就是 Chinese，但翻译器还没加载。
//   如果只判断 m_lang == lang 就返回，中文界面就永远加载不了翻译文件。
//   加上"翻译器为空"这个条件，保证首次一定会加载。
// ============================================================================
void LanguageManager::setLanguage(Language lang)
{
    // 首启动时 m_lang 可能已经是 Chinese，但翻译器还没加载，必须继续
    if (m_lang == lang && !m_translator->isEmpty()) {
        return;
    }

    // 卸载旧翻译器。qApp 是全局 QApplication 指针，Qt 提供的便捷宏
    if (m_translator) {
        qApp->removeTranslator(m_translator);
    }

    // 加载新翻译文件
    if (!m_translator->load(qmFile(lang))) {
        // 翻译文件缺失时退回英文原文，但不影响运行
        // 用一个空的 QTranslator 顶替，保证后面 installTranslator 不会传空指针
        m_translator = new QTranslator(this);
    }

    // 安装到应用程序：从此刻起 tr() 会根据这个翻译器输出对应语言
    qApp->installTranslator(m_translator);

    // 记住当前语言，并写入配置文件，下次启动自动恢复
    m_lang = lang;
    SettingsManager::instance()->setLanguage(static_cast<int>(lang));

    // 通知所有监听者：MainWindow 收到后会调用各模块的 retranslateUi()
    emit languageChanged(lang);
}
