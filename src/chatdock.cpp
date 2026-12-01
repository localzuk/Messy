// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "chatdock.h"

#include <KWindowSystem>
#include <KX11Extras>
#include <LayerShellQt/Window>

#include <QGuiApplication>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QSplitter>
#include <QStyle>
#include <QWindow>

ChatDock::ChatDock(DockSide side, int width, QScreen *screen)
    : QWidget(nullptr, Qt::Window | Qt::FramelessWindowHint)
    , m_side(side == DockSide::Left ? DockSide::Left : DockSide::Right)
    , m_width(width)
    , m_screen(screen ? screen : QGuiApplication::primaryScreen())
    , m_layout(new QHBoxLayout(this))
    , m_splitter(new QSplitter(Qt::Vertical, this))
    , m_grip(new DockGrip(this))
{
    setWindowTitle(QStringLiteral("Messy Chat Dock"));
    setWindowIcon(QGuiApplication::windowIcon());
    setAutoFillBackground(true);
    setMinimumWidth(minWidth);

    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setHandleWidth(style()->pixelMetric(QStyle::PM_SplitterWidth) + 2);
    connect(m_splitter, &QSplitter::splitterMoved, this, &ChatDock::layoutChanged);
    arrangeGrip();

}

// The layer-shell role is set on the native window before it is shown. It is
// looked up afresh each time rather than kept: Qt recreates the native window
// when a web view first joins the dock (it needs a GPU surface), and a kept
// pointer would outlive it.
LayerShellQt::Window *ChatDock::layer()
{
    if (!KWindowSystem::isPlatformWayland()) {
        return nullptr;
    }
    if (!windowHandle()) {
        create();
    }
    auto *layer = LayerShellQt::Window::get(windowHandle());
    layer->setScope(QStringLiteral("messy-chat-dock"));
    layer->setLayer(LayerShellQt::Window::LayerTop);
    // Takes keyboard focus when clicked, like a normal window, but never
    // grabs it.
    layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityOnDemand);
    layer->setCloseOnDismissed(false);
    return layer;
}

QList<QWidget *> ChatDock::chats() const
{
    QList<QWidget *> list;
    for (int i = 0; i < m_splitter->count(); ++i) {
        list << m_splitter->widget(i);
    }
    return list;
}

void ChatDock::add(QWidget *chat)
{
    if (isFull() || chats().contains(chat)) {
        return;
    }
    const int before = m_splitter->count();
    m_splitter->addWidget(chat); // reparents: the chat stops being a window
    chat->show();
    if (before == 1) {
        // Share the height evenly with the one already there.
        const int h = m_splitter->height() > 0 ? m_splitter->height() : (m_screen ? m_screen->availableGeometry().height() : 800);
        m_splitter->setSizes({h / 2, h - h / 2});
    }
    if (!isVisible()) {
        applyPlacement();
        show();
    }
    Q_EMIT layoutChanged();
}

void ChatDock::remove(QWidget *chat)
{
    if (!chats().contains(chat)) {
        return;
    }
    chat->hide();
    chat->setParent(nullptr);
    if (m_splitter->count() == 0) {
        hide(); // unmapping releases the reserved space
    }
    Q_EMIT layoutChanged();
}

QList<int> ChatDock::splitSizes() const
{
    return m_splitter->sizes();
}

void ChatDock::setSplitSizes(const QList<int> &sizes)
{
    if (sizes.size() == m_splitter->count() && sizes.size() > 1) {
        m_splitter->setSizes(sizes);
    }
}

void ChatDock::setSide(DockSide side)
{
    if (side == DockSide::None || side == m_side) {
        return;
    }
    m_side = side;
    arrangeGrip();
    applyPlacement();
    Q_EMIT layoutChanged();
}

void ChatDock::setDockScreen(QScreen *screen)
{
    if (!screen || screen == m_screen) {
        return;
    }
    m_screen = screen;
    // A layer surface's output is fixed when it is mapped, so remap it.
    const bool visible = isVisible();
    if (visible) {
        hide();
    }
    applyPlacement();
    if (visible) {
        show();
    }
    Q_EMIT layoutChanged();
}

int ChatDock::maxWidth() const
{
    const int screenWidth = m_screen ? m_screen->availableGeometry().width() : 1920;
    return std::max(minWidth, screenWidth * 2 / 3);
}

void ChatDock::setDockWidth(int width, bool reserve)
{
    width = std::clamp(width, minWidth, maxWidth());
    if (width != m_width) {
        m_width = width;
        if (auto *l = isVisible() ? layer() : nullptr) {
            l->setDesiredSize(QSize(m_width, 0));
        }
        resize(m_width, height());
    }
    if (reserve) {
        // Reserving on every pixel of a drag would make KWin re-fit every
        // maximised window each time; once, on release, is enough.
        applyPlacement();
        Q_EMIT layoutChanged();
    }
}

// The grip sits on the edge facing the rest of the screen.
void ChatDock::arrangeGrip()
{
    m_layout->removeWidget(m_grip);
    m_layout->removeWidget(m_splitter);
    if (m_side == DockSide::Left) {
        m_layout->addWidget(m_splitter, 1);
        m_layout->addWidget(m_grip);
    } else {
        m_layout->addWidget(m_grip);
        m_layout->addWidget(m_splitter, 1);
    }
}

void ChatDock::applyPlacement()
{
    m_width = std::clamp(m_width, minWidth, maxWidth());
    if (m_splitter->count() == 0) {
        return; // placed when the first chat arrives (see layer())
    }
    if (LayerShellQt::Window *l = layer()) {
        using LS = LayerShellQt::Window;
        const LS::Anchor edge = m_side == DockSide::Left ? LS::AnchorLeft : LS::AnchorRight;
        // Anchored to its edge and both ends: the compositor makes it as tall
        // as the space between panels, and the exclusive zone is
        // subtracted from the area maximised windows fill.
        l->setAnchors(LS::Anchors(edge | LS::AnchorTop | LS::AnchorBottom));
        l->setExclusiveEdge(edge);
        l->setExclusiveZone(m_width);
        l->setDesiredSize(QSize(m_width, 0));
        if (m_screen) {
            l->setScreen(m_screen);
        }
        resize(m_width, m_screen ? m_screen->availableGeometry().height() : height());
        return;
    }
    if (KWindowSystem::isPlatformX11()) {
        applyX11Placement();
        return;
    }
    // Elsewhere there is no way to reserve space; just stand at the edge.
    if (m_screen) {
        const QRect area = m_screen->availableGeometry();
        setGeometry(m_side == DockSide::Left ? area.x() : area.right() - m_width + 1, area.y(), m_width, area.height());
    }
}

void ChatDock::applyX11Placement()
{
    if (!m_screen) {
        return;
    }
    const QRect screen = m_screen->geometry();
    const QRect area = m_screen->availableGeometry();
    setGeometry(m_side == DockSide::Left ? screen.x() : screen.right() - m_width + 1, area.y(), m_width, area.height());

    const WId id = winId();
    KX11Extras::setType(id, NET::Dock);
    KX11Extras::setOnAllDesktops(id, true);
    // Struts are measured from the edge of the whole desktop, not the screen.
    const QRect desktop = m_screen->virtualGeometry();
    if (m_side == DockSide::Left) {
        KX11Extras::setExtendedStrut(id, screen.x() - desktop.x() + m_width, area.top(), area.bottom(), 0, 0, 0, 0, 0, 0, 0, 0, 0);
    } else {
        KX11Extras::setExtendedStrut(id, 0, 0, 0, desktop.right() - screen.right() + m_width, area.top(), area.bottom(), 0, 0, 0, 0, 0, 0);
    }
}

// ---- DockGrip ----------------------------------------------------------------

DockGrip::DockGrip(ChatDock *dock)
    : QWidget(dock)
    , m_dock(dock)
{
    setCursor(Qt::SizeHorCursor);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
}

QSize DockGrip::sizeHint() const
{
    return QSize(std::max(4, style()->pixelMetric(QStyle::PM_SplitterWidth) + 2), 0);
}

void DockGrip::paintEvent(QPaintEvent *)
{
    // A hairline separating the dock from what's beside it, in the colour
    // Breeze uses for frames.
    QPainter p(this);
    QColor line = palette().windowText().color();
    line.setAlphaF(0.2);
    const int x = m_dock->side() == DockSide::Left ? width() - 1 : 0;
    p.fillRect(QRect(x, 0, 1, height()), line);
}

int DockGrip::widthAt(QMouseEvent *event) const
{
    const int x = mapTo(m_dock, event->position().toPoint()).x();
    if (m_dock->side() == DockSide::Left) {
        return x + (width() - m_pressX);
    }
    return m_dock->width() - x + m_pressX;
}

void DockGrip::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_pressX = event->position().toPoint().x();
    }
}

void DockGrip::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging) {
        m_dock->setDockWidth(widthAt(event), false);
    }
}

void DockGrip::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_dragging && event->button() == Qt::LeftButton) {
        m_dragging = false;
        m_dock->setDockWidth(widthAt(event), true);
    }
}
