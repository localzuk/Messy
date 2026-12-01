// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QPointer>
#include <QTimer>
#include <QWidget>

#include "chatdock.h"

class PageBridge;
class QAction;
class QToolBar;
class PinnedChats;
class QWebEngineView;
class WebPage;

/// One conversation in a window of its own: no chat list, top bar or details
/// card. Several can be open at once. Each holds its own copy of Facebook's
/// web app, so a hidden one is discarded after a few minutes, freeing its
/// memory; it reloads when shown again. (It isn't frozen: Facebook elects one
/// of its open copies to deliver notifications, and a frozen copy holding
/// that role would swallow them.)
class ChatWindow : public QWidget
{
    Q_OBJECT
public:
    ChatWindow(const QString &path, const QString &name, PinnedChats *pins);

    QString path() const
    {
        return m_path;
    }
    void setName(const QString &name);

    /// Shows, raises and focuses the window (or the dock holding it).
    void open();

    /// Whether the chat sits in the dock rather than a window of its own.
    bool isDocked() const
    {
        return !isWindow();
    }
    /// Keeps the Dock menu in step: which side the dock is on (if it
    /// exists), and whether it has room for this chat.
    void setDockState(DockSide dockSide, bool dockFull);
    /// Restores this chat's own window size after leaving the dock.
    void restoreWindowSize();
    void saveSize();

Q_SIGNALS:
    void openInMainWindowRequested(const QString &path);
    /// DockSide::None: back to a window of its own.
    void dockRequested(DockSide side);
    /// Closed while docked: leave the dock and hide.
    void dockCloseRequested();

protected:
    void closeEvent(QCloseEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void setupActions();
    void startLoad();
    void tryOpen(int attempt, int generation);
    void applyPanels();
    void updatePinAction();
    void showContextMenu(const QPoint &pos);
    void updateDockAction();

    QString m_path;
    QString m_name;
    QWebEngineView *m_view;
    WebPage *m_page;
    PageBridge *m_bridge;
    PinnedChats *m_pins;
    QTimer m_discard;
    QTimer m_openFallback;
    bool m_waitingForList = false;
    int m_loadGeneration = 0;

    QToolBar *m_toolBar;
    QAction *m_pinAction = nullptr;
    QAction *m_detailsAction = nullptr;
    QAction *m_chatListAction = nullptr;
    QAction *m_topBarAction = nullptr;
    QAction *m_mainAction = nullptr;
    QAction *m_toolBarAction = nullptr;
    QAction *m_dockAction = nullptr;
    QAction *m_dockLeftAction = nullptr;
    QAction *m_dockRightAction = nullptr;
    QAction *m_undockAction = nullptr;
    DockSide m_dockSide = DockSide::None;
    bool m_dockFull = false;
};

/// Keeps one ChatWindow per conversation.
class ChatWindows : public QObject
{
    Q_OBJECT
public:
    explicit ChatWindows(PinnedChats *pins, QObject *parent = nullptr);
    ~ChatWindows() override;

    void open(const QString &path, const QString &name);
    /// From a pinned tray entry: hides the window when it's already in front.
    void toggle(const QString &path, const QString &name);
    /// Re-applies zoom and other shared settings.
    void applySettings();

    /// Puts a chat in the dock on the given side (moving the dock there if
    /// it is on the other one), or takes it out with DockSide::None.
    void dock(const QString &path, const QString &name, DockSide side);
    /// Brings back the chats that were docked when Messy last quit.
    void restoreDock();
    DockSide dockSideOf(const QString &path) const;

Q_SIGNALS:
    void openInMainWindowRequested(const QString &path);
    void dockChanged();

private:
    ChatWindow *window(const QString &path, const QString &name);
    void dockWindow(ChatWindow *w, DockSide side);
    void undockWindow(ChatWindow *w, bool show);
    void saveDock();
    void updateDockStates();

    PinnedChats *m_pins;
    QPointer<ChatDock> m_dock;
    bool m_restoring = false;
    QHash<QString, QPointer<ChatWindow>> m_windows;
};
