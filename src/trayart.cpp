// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "trayart.h"

#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>

namespace
{
// Sizes Plasma's tray asks for, at 1x and 2x.
constexpr int sizes[] = {16, 22, 24, 32, 44, 48, 64};

QColor textColor()
{
    return QGuiApplication::palette().color(QPalette::Active, QPalette::WindowText);
}

QString badgeText(int count)
{
    return count > 9 ? QStringLiteral("9+") : QString::number(count);
}

// Draws the badge in 22-unit coordinates: a circle in the top-right corner
// with a 1-unit transparent ring separating it from the artwork.
void paintBadge(QPainter &p, int count)
{
    const QString text = badgeText(count);
    const qreal w = text.size() > 1 ? 13.0 : 10.0;
    const QRectF badge(22 - w, 0, w, 10);

    p.save();
    p.setCompositionMode(QPainter::CompositionMode_Clear);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::black);
    p.drawRoundedRect(badge.adjusted(-1, -1, 1, 1), 6, 6);
    p.restore();

    const QPalette pal = QGuiApplication::palette();
    p.setPen(Qt::NoPen);
    p.setBrush(pal.color(QPalette::Active, QPalette::Highlight));
    p.drawRoundedRect(badge, 5, 5);

    QFont f = QGuiApplication::font();
    f.setBold(true);
    f.setPixelSize(text.size() > 1 ? 7 : 8);
    p.setFont(f);
    p.setPen(pal.color(QPalette::Active, QPalette::HighlightedText));
    p.drawText(badge, Qt::AlignCenter, text);
}

template<typename Paint>
QIcon render(Paint paint)
{
    QIcon icon;
    for (int size : sizes) {
        QPixmap pm(size, size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);
        paint(p, size);
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}
}

QIcon TrayArt::withBadge(const QIcon &base, int count)
{
    if (count <= 0) {
        return base;
    }
    return render([&](QPainter &p, int size) {
        p.drawPixmap(0, 0, base.pixmap(QSize(size, size)));
        p.scale(size / 22.0, size / 22.0);
        paintBadge(p, count);
    });
}

QIcon TrayArt::monogram(const QString &name, bool unread)
{
    QString initial;
    for (const QChar &c : name) {
        if (c.isLetterOrNumber()) {
            initial = c.toUpper();
            break;
        }
    }
    if (initial.isEmpty()) {
        initial = QStringLiteral("?");
    }

    return render([&](QPainter &p, int size) {
        p.scale(size / 22.0, size / 22.0);
        const QColor color = textColor();

        // Same bubble geometry as Messy's tray icon (front bubble), enlarged
        // to fill the 22 px canvas: 1 px outline with a tail at the bottom right.
        QPainterPath bubble;
        bubble.moveTo(2.5, 3.5);
        bubble.lineTo(19.5, 3.5);
        bubble.lineTo(19.5, 16.5);
        bubble.lineTo(17.5, 16.5);
        bubble.lineTo(17.5, 19.5);
        bubble.lineTo(14.5, 16.5);
        bubble.lineTo(2.5, 16.5);
        bubble.closeSubpath();
        p.setPen(QPen(color, 1.0, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPath(bubble);

        QFont f = QGuiApplication::font();
        f.setBold(true);
        f.setPixelSize(10);
        p.setFont(f);
        p.setPen(color);
        p.drawText(QRectF(3, 4, 16, 12), Qt::AlignCenter, initial);

        if (unread) {
            // The unread dot from Messy's unread tray icon, cut out of the bubble.
            p.save();
            p.setCompositionMode(QPainter::CompositionMode_Clear);
            p.setPen(Qt::NoPen);
            p.setBrush(Qt::black);
            p.drawEllipse(QPointF(18, 4.5), 4.2, 4.2);
            p.restore();
            p.setPen(Qt::NoPen);
            p.setBrush(QGuiApplication::palette().color(QPalette::Active, QPalette::Highlight));
            p.drawEllipse(QPointF(18, 4.5), 3, 3);
        }
    });
}
