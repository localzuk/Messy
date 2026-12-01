// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QPointer>
#include <QWidget>

class QHBoxLayout;
#include <QScreen>
class QSplitter;
class DockGrip;

namespace LayerShellQt
{
class Window;
}

enum class DockSide {
    None,
    Left,
    Right,
};

/// A strip along the left or right edge of a screen holding one or two chat
/// windows, one above the other. Like a Plasma panel, it reserves its width:
/// KWin shrinks maximised windows to the space beside it, and windows
/// maximised later fit there too.
///
/// On Wayland it is a layer-shell surface with an exclusive zone (the
/// protocol Plasma's own panels use); on X11 a dock window with a strut.
class ChatDock : public QWidget
{
    Q_OBJECT
public:
    static constexpr int maxChats = 2;
    static constexpr int minWidth = 320;

    explicit ChatDock(DockSide side, int width, QScreen *screen);

    DockSide side() const
    {
        return m_side;
    }
    void setSide(DockSide side);

    /// Moves the dock to another screen.
    void setDockScreen(QScreen *screen);
    QScreen *dockScreen() const
    {
        return m_screen;
    }

    QList<QWidget *> chats() const;
    bool isFull() const
    {
        return chats().size() >= maxChats;
    }
    /// Adds a chat below the ones already docked and shows the dock.
    void add(QWidget *chat);
    /// Takes a chat out (it is left without a parent, hidden). The dock hides
    /// itself, giving the space back, once it's empty.
    void remove(QWidget *chat);

    QList<int> splitSizes() const;
    void setSplitSizes(const QList<int> &sizes);

    /// Width while dragging the grip; the reservation follows on release.
    void setDockWidth(int width, bool reserve);
    int dockWidth() const
    {
        return m_width;
    }

Q_SIGNALS:
    /// Width, side, screen or split changed: worth saving.
    void layoutChanged();

private:
    LayerShellQt::Window *layer();
    void applyPlacement();
    void applyX11Placement();
    void arrangeGrip();
    int maxWidth() const;

    DockSide m_side;
    int m_width;
    QPointer<QScreen> m_screen;
    QHBoxLayout *m_layout;
    QSplitter *m_splitter;
    DockGrip *m_grip;
};

/// The handle on the dock's inner edge: drag to resize.
class DockGrip : public QWidget
{
    Q_OBJECT
public:
    explicit DockGrip(ChatDock *dock);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    int widthAt(QMouseEvent *event) const;

    ChatDock *m_dock;
    bool m_dragging = false;
    int m_pressX = 0;
};
