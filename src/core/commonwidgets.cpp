/**
 * @file    commonwidgets.cpp
 * @brief   LedIndicator 实现 — 自定义 QPainter 绘图
 *
 * 【Qt 绘图三步曲】
 *   1. 创建 QPainter(this) — 绑定到当前控件
 *   2. 设置画刷(QBrush)和画笔(QPen)
 *   3. 调用绘制函数(drawEllipse/drawRect/drawText...)
 *
 * 【QPainter 坐标系统】
 *   原点 (0,0) 在控件左上角，x 轴向右，y 轴向下。
 *   event->rect() 返回需要重绘的矩形区域（可以只画这个区域优化性能）。
 */
#include "commonwidgets.h"
#include <QPainter>
#include <QPaintEvent>

LedIndicator::LedIndicator(QWidget *parent) : QWidget(parent)
{
    setFixedSize(14, 14);  // LED 圆点固定 14×14 像素
}

void LedIndicator::setOn(bool on)
{
    if (m_on != on) {
        m_on = on;
        update();  // 触发 paintEvent() — 不要直接调用 paintEvent！
    }
}

void LedIndicator::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);  // 抗锯齿：圆点更平滑

    // 根据状态选择颜色
    QColor color = m_on ? QColor("#22c55e") : QColor("#888888");

    // 画实心圆
    painter.setBrush(color);       // 填充色
    painter.setPen(Qt::NoPen);     // 无边框
    painter.drawEllipse(rect().adjusted(1, 1, -1, -1));  // 留 1px 边距
}
