/**
 * @file    httpmodule.h
 * @brief   HTTP 功能模块 — 连接"Qt Widgets 主程序"和"QML 界面"的桥梁
 *
 * ==================== 小白课堂：HttpModule 是什么角色？ ====================
 *
 *   本项目的 HTTP 功能分三层：
 *     HttpUI.qml   （界面层）：画按钮、输入框，用户在这里操作
 *     HttpModule   （本类，适配层）：把 QML 的调用翻译成 C++ 调用，
 *                                 把 C++ 的数据变成 QML 能绑定的属性
 *     HttpBackend  （底层）：真正发网络请求、收响应
 *
 *   为什么需要中间这一层？
 *   因为 QML 不能直接 new C++ 业务对象，也不能直接调用普通 C++ 函数。
 *   通过 Q_PROPERTY + Q_INVOKABLE + contextProperty，
 *   QML 才能像操作普通 JavaScript 对象一样操作 C++ 对象。
 *
 * 【必须记住的三板斧】
 *   Q_PROPERTY  → 暴露属性，QML 里 module.url 这样读写
 *   Q_INVOKABLE → 暴露方法，QML 里 module.sendRequest(...) 这样调用
 *   signals     → 暴露事件，QML 里 onBusyChanged: {} 这样监听
 */

#ifndef HTTPMODULE_H
#define HTTPMODULE_H

#include <QWidget>
#include "modulebase.h"
#include "httpbackend.h"
#include <QQuickWidget>

class HttpModule : public ModuleBase
{
    Q_OBJECT  // 启用元对象系统：没有它，下面所有 Q_PROPERTY/Q_INVOKABLE 都失效

    // ==================== 【修复】按钮状态问题 ====================
    // HttpUI.qml 读取的是 module.busy，之前这里暴露的是 isBusy，
    // QML 里 module.busy 一直是 undefined，按钮文字和状态灯自然不会切换。
    // 现在额外暴露一个 busy 属性（和 isBusy 指向同一个值），QML 就能正确绑定。
    Q_PROPERTY(bool busy READ isBusy NOTIFY busyChanged)
    Q_PROPERTY(bool isBusy READ isBusy NOTIFY busyChanged)   // 兼容旧调用方
    Q_PROPERTY(bool isReady READ isReady NOTIFY readyChanged)

    // ==================== QML 中可编辑的配置字段 ====================
    // WRITE 关键字：允许从 QML 反向赋值。
    // 比如 QML 里 module.url = "http://xxx"，就会调用 setUrl()
    Q_PROPERTY(int method READ method WRITE setMethod NOTIFY methodChanged)
    Q_PROPERTY(QString url READ url WRITE setUrl NOTIFY urlChanged)
    Q_PROPERTY(QString headers READ headers WRITE setHeaders NOTIFY headersChanged)
    Q_PROPERTY(QString body READ body WRITE setBody NOTIFY bodyChanged)

    // 只读属性：响应结果，QML 只显示不修改
    Q_PROPERTY(int statusCode READ statusCode NOTIFY statusCodeChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)

    // MEMBER 写法：直接把 C++ 成员变量暴露给 QML，不用写 getter/setter
    Q_PROPERTY(QString lastUrl MEMBER m_lastUrl)
    Q_PROPERTY(QString lastMethod MEMBER m_lastMethod)

public:
    explicit HttpModule(QWidget *parent = nullptr);
    ~HttpModule() override;

    // ==================== 实现基类的纯虚函数 ====================
    // Http 不像串口/UDP 那样有"连接"概念，所以 open() 永远成功
    bool    open() override { return true; }
    void    close() override;
    qint64  writeData(const QByteArray &data) override { return -1; } // HTTP 不用基类的发送框
    QString moduleName() const override { return "HTTP"; }

    void    retranslateUi() override;

    // ==================== 属性 getter ====================
    bool    isBusy() const;
    bool    isReady() const { return m_isReady; }

    int     method() const { return m_method; }
    QString url() const { return m_url; }
    QString headers() const { return m_headers; }
    QString body() const { return m_body; }

    int     statusCode() const;
    QString statusText() const;

    // ==================== 属性 setter ====================
    void setMethod(int index);
    void setUrl(const QString &url);
    void setHeaders(const QString &headers);
    void setBody(const QString &body);

    // ==================== 给 QML 调用的操作方法 ====================
    /**
     * 发起 HTTP 请求
     * @param methodIndex 方法索引：0=GET 1=POST 2=PUT 3=DELETE（对应 QML 下拉框）
     * @param url         完整网址
     * @param headersStr  请求头多行文本
     * @param body        请求体
     */
    Q_INVOKABLE void sendRequest(int methodIndex, const QString &url,
                                 const QString &headersStr, const QString &body);

    /// 取消当前请求（QML 的"取消"按钮调用）
    Q_INVOKABLE void cancelRequest();

    /// 把当前配置保存到 SettingsManager（下次启动自动恢复）
    Q_INVOKABLE void saveConfig();

    /// 从 SettingsManager 读取保存的配置
    Q_INVOKABLE void loadConfig();

signals:
    // ==================== 通知 QML 界面刷新 ====================
    void busyChanged();        ///< 请求开始/结束 → 按钮文字切换
    void readyChanged();       ///< 可用状态变化
    void methodChanged();
    void urlChanged();
    void headersChanged();
    void bodyChanged();
    void statusCodeChanged();
    void statusTextChanged();
    /// 响应正文到达 → MainWindow 会把数据转给 Chart 模块尝试画图
    void dataReceived(const QByteArray &data);

private:
    /// 创建 QQuickWidget，加载 HttpUI.qml，并把本对象暴露给 QML
    void setupQmlUi();

    /// 真正干活的底层对象
    HttpBackend  *m_backend = nullptr;

    /// 嵌入 QWidget 程序的 QML 容器（QML 界面就画在这个控件里）
    QQuickWidget *m_quickWidget = nullptr;

    // ===== 配置数据 =====
    bool m_isReady = true;          // HTTP 无常驻连接，创建后即处于可用状态
    int m_method = 0;               // 0=GET 1=POST 2=PUT 3=DELETE
    QString m_url = "https://httpbin.org/get";  // 默认测试网址（httpbin 是公开的 HTTP 测试服务）
    QString m_headers;
    QString m_body;

    QString m_lastUrl = "http://127.0.0.1:8080/api/data";  // 保存的上次地址
    QString m_lastMethod = "GET";                          // 保存的上次方法
};

// 空实现：HTTP 界面的文字全在 QML 里写死，语言切换时无需额外处理
inline void HttpModule::retranslateUi() {}

#endif // HTTPMODULE_H
