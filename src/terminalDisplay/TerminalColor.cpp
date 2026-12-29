/*
    SPDX-FileCopyrightText: 2020-2020 Gustavo Carneiro <gcarneiroa@hotmail.com>
    SPDX-FileCopyrightText: 2007-2008 Robert Knight <robertknight@gmail.com>
    SPDX-FileCopyrightText: 1997, 1998 Lars Doelle <lars.doelle@on-line.de>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Own
#include "TerminalColor.h"

// Konsole
#include "colorscheme/ColorScheme.h"

// Qt
#include <QApplication>
#include <QDynamicPropertyChangeEvent>
#include <QPalette>
#include <QTimer>

namespace Konsole
{
TerminalColor::TerminalColor(QObject *parent)
    : QObject(parent)
{
    setColorTable(ColorScheme::defaultTable);
    if (qEnvironmentVariableIntValue("CHENGYU_SESSION") == 1) {
        qApp->installEventFilter(this);
    }
}

bool TerminalColor::isChengyuScheme(QStringView scheme)
{
    return scheme == u"ChengyuGlass" || scheme == u"chengyu-light" || scheme == u"chengyu-dark" || scheme == u"chengyu-light-glass"
        || scheme == u"chengyu-dark-glass";
}

bool TerminalColor::usesChengyuScheme() const
{
    return m_chengyuScheme;
}

void TerminalColor::applyProfile(const Profile::Ptr &profile, const std::shared_ptr<const ColorScheme> &colorScheme, uint sessionId)
{
    m_chengyuScheme = qEnvironmentVariableIntValue("CHENGYU_SESSION") == 1 && isChengyuScheme(profile->colorScheme());
    QColor table[TABLE_COLORS];
    colorScheme->getColorTable(table, sessionId);
    setColorTable(table);
    setOpacity(colorScheme->opacity());

    m_cursorColor = profile->useCustomCursorColor() ? profile->customCursorColor() : QColor();
    m_cursorTextColor = profile->useCustomCursorColor() ? profile->customCursorTextColor() : QColor();
    m_defaultForeColor = colorScheme->foregroundColor();
    m_defaultBackColor = colorScheme->backgroundColor();
    m_profileForeground = m_defaultForeColor;
    m_profileBackground = m_defaultBackColor;
    m_profileOpacity = colorScheme->opacity();
    if (m_chengyuScheme && !qApp->property("_chengyuTerminalColors").toMap().isEmpty()) {
        refreshDesktopColors();
    }
}

bool TerminalColor::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == qApp && event->type() == QEvent::DynamicPropertyChange
        && static_cast<QDynamicPropertyChangeEvent *>(event)->propertyName() == "_chengyuTerminalColors") {
        refreshDesktopColors();
    }
    return false;
}

void TerminalColor::refreshDesktopColors()
{
    if (!m_chengyuScheme || !m_profileBackground.isValid()) {
        return;
    }
    const auto colors = qApp->property("_chengyuTerminalColors").toMap();
    const auto background = colors.value(QStringLiteral("background"), m_profileBackground).value<QColor>();
    m_defaultBackColor = background;
    m_defaultBackColor.setAlpha(255);
    m_defaultForeColor = colors.value(QStringLiteral("foreground"), m_profileForeground).value<QColor>();
    m_colorTable[DEFAULT_BACK_COLOR] = m_defaultBackColor;
    m_colorTable[DEFAULT_FORE_COLOR] = m_defaultForeColor;
    setOpacity(colors.isEmpty() ? m_profileOpacity : background.alphaF());
}

QColor TerminalColor::backgroundColor() const
{
    return m_colorTable[DEFAULT_BACK_COLOR];
}

QColor TerminalColor::foregroundColor() const
{
    return m_colorTable[DEFAULT_FORE_COLOR];
}

void TerminalColor::setColorTable(const QColor *table)
{
    std::copy(table, table + TABLE_COLORS, m_colorTable);
    setBackgroundColor(m_colorTable[DEFAULT_BACK_COLOR]);
    onColorsChanged();
}

const QColor *TerminalColor::colorTable() const
{
    return m_colorTable;
}

void TerminalColor::setOpacity(qreal opacity)
{
    QColor color(m_blendColor);
    color.setAlphaF(opacity);
    m_opacity = opacity;

    m_blendColor = color.rgba();
    onColorsChanged();
}

void TerminalColor::visualBell()
{
    swapFGBGColors();
    QTimer::singleShot(200, this, &TerminalColor::swapFGBGColors);
}

qreal TerminalColor::opacity() const
{
    return m_opacity;
}

QRgb TerminalColor::blendColor() const
{
    return m_blendColor;
}

void TerminalColor::setCursorColor(const QColor &color)
{
    m_cursorColor = color;
    onColorsChanged();
}

void TerminalColor::setBackgroundColor(const QColor &color)
{
    if (color == QColor()) {
        m_colorTable[DEFAULT_BACK_COLOR] = m_defaultBackColor;
    } else {
        m_colorTable[DEFAULT_BACK_COLOR] = color;
    }
    onColorsChanged();
}

void TerminalColor::setForegroundColor(const QColor &color)
{
    if (color == QColor()) {
        m_colorTable[DEFAULT_FORE_COLOR] = m_defaultForeColor;
    } else {
        m_colorTable[DEFAULT_FORE_COLOR] = color;
    }
    onColorsChanged();
}

void TerminalColor::onColorsChanged()
{
    QPalette palette = QApplication::palette();

    QColor buttonTextColor = m_colorTable[DEFAULT_FORE_COLOR];
    QColor backgroundColor = m_colorTable[DEFAULT_BACK_COLOR];
    backgroundColor.setAlphaF(m_opacity);

    QColor buttonColor = backgroundColor.toHsv();
    if (buttonColor.valueF() < 0.5) {
        buttonColor = buttonColor.lighter();
    } else {
        buttonColor = buttonColor.darker();
    }
    palette.setColor(QPalette::Button, buttonColor);
    palette.setColor(QPalette::Window, backgroundColor);
    palette.setColor(QPalette::Base, backgroundColor);
    palette.setColor(QPalette::WindowText, buttonTextColor);
    palette.setColor(QPalette::ButtonText, buttonTextColor);

    QWidget *widget = qobject_cast<QWidget *>(parent());

    widget->setPalette(palette);

    Q_EMIT onPalette(palette);

    widget->update();
}

void TerminalColor::swapFGBGColors()
{
    QColor color = m_colorTable[DEFAULT_BACK_COLOR];
    m_colorTable[DEFAULT_BACK_COLOR] = m_colorTable[DEFAULT_FORE_COLOR];
    m_colorTable[DEFAULT_FORE_COLOR] = color;

    onColorsChanged();
}

}

#include "moc_TerminalColor.cpp"
