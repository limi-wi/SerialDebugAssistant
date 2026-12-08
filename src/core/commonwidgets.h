/**
 * @file    commonwidgets.h
 * @brief   通用自定义控件 — LedIndicator（Core 层）
 *
 * ==================== 新员工培训要点 ====================
 *
 * 【为什么需要自定义控件？】
 *   Qt 提供了 QPushButton/QLabel/QComboBox 等标准控件，
 *   但有时候标准控件不够用。比如"LED 指示灯"——一个绿色/灰色的圆点，
 *   表示串口/UDP 是否连接。Qt 没有现成的"LED 圆点"控件，需要自己画。
 *
 * 【自定义控件的两种方式】
 *   1. 继承 QWidget + 重写 paintEvent()  — 完全自绘（本类采用）
 *   2. 组合现有控件（如 QFrame + QLabel）— 简单场景够用
 *
 * 【paintEvent 是什么】
 *   Qt 在需要重绘控件时调用 paintEvent()。
 *   你需要一个 QPainter 对象来"画"东西：
 *     - setBrush() 设置填充
 *     - setPen() 设置边框
 *     - drawEllipse() 画圆
 *   所有这些操作都在 paintEvent 里完成。
 *
 * 【Q_PROPERTY 宏】
 *   把 C++ 属性暴露给 QML/QSS：
 *     Q_PROPERTY(bool on READ isOn WRITE setOn)
 *   可以用 QSS 设置：LedIndicator[on="true"] { color: green; }
 */

#ifndef COMMONWIDGETS_H
#define COMMONWIDGETS_H

#include <QWidget>

class LedIndicator : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(bool on READ isOn WRITE setOn)  ///< 暴露 on 属性

public:
    explicit LedIndicator(QWidget *parent = nullptr);

    bool isOn() const { return m_on; }

public slots:
    void setOn(bool on);  ///< true=亮(绿), false=灭(灰)

protected:
    /// 重写 paintEvent — 在这里画 LED 圆点
    void paintEvent(QPaintEvent *event) override;

private:
    bool m_on = false;
};

#endif // COMMONWIDGETS_H
