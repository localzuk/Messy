// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>

class KStatusNotifierItem;
class QAction;
class QWidget;

/// System tray entry plus the unread badge on the task manager entry.
class TrayIcon : public QObject
{
    Q_OBJECT
public:
    explicit TrayIcon(QWidget *window, QObject *parent = nullptr);

    void setVisible(bool visible);
    bool isVisible() const;
    void addMenuAction(QAction *action);
    void setUnreadCount(int count);
    void refresh()
    {
        setUnreadCount(m_unread);
    }
    int unreadCount() const
    {
        return m_unread;
    }

Q_SIGNALS:
    /// The tray's own "Quit" was chosen.
    void quitRequested();
    /// The tray icon was clicked; active is true when the window is shown.
    void activated(bool active);

private:
    void updateBadge();

    QWidget *m_window;
    KStatusNotifierItem *m_item = nullptr;
    int m_unread = 0;
};
