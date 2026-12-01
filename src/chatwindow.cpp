// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "chatwindow.h"

#include "config-messy.h"
#include "contextmenu.h"
#include "diagnostics.h"
#include "messysettings.h"
#include "pagebridge.h"
#include "pinnedchats.h"
#include "webpage.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>
#include <KStandardShortcut>
#include <KWindowSystem>

#include <QAction>
#include <QCloseEvent>
#include <QCryptographicHash>
#include <QApplication>
#include <QGuiApplication>
#include <QMenu>
#include <QStyle>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWebEngineFullScreenRequest>
#include <QWebEngineView>
#include <QWindow>

namespace
{
constexpr auto discardAfter = std::chrono::minutes(5);

KConfigGroup sizeGroup(const QString &path)
{
    const QByteArray id = QCryptographicHash::hash(PinnedChats::normalise(path).toUtf8(), QCryptographicHash::Sha1).toHex().left(12);
    return KSharedConfig::openStateConfig()->group(QStringLiteral("ChatWindow ") + QString::fromLatin1(id));
}
}

ChatWindow::ChatWindow(const QString &path, const QString &name, PinnedChats *pins)
    : QWidget(nullptr, Qt::Window) // a window of its own, not tied to the main one
    , m_path(PinnedChats::normalise(path))
    , m_view(new QWebEngineView(this))
    , m_page(new WebPage(m_view))
    , m_bridge(new PageBridge(m_page, this))
    , m_pins(pins)
    , m_toolBar(new QToolBar(this))
{
    setWindowIcon(QGuiApplication::windowIcon());
    setName(name);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_toolBar);
    layout->addWidget(m_view);

    m_page->setBackgroundColor(palette().window().color());
    m_view->setPage(m_page);
    m_view->setZoomFactor(MessySettings::zoomFactor());
    m_view->setContextMenuPolicy(Qt::CustomContextMenu);
    ContextMenu::setupPageActions(m_view);
    connect(m_view, &QWidget::customContextMenuRequested, this, &ChatWindow::showContextMenu);
    connect(m_page, &QWebEnginePage::fullScreenRequested, this, [this](QWebEngineFullScreenRequest request) {
        if (isDocked()) {
            request.reject(); // the dock is a fixed strip; no full screen there
            return;
        }
        request.toggleOn() ? showFullScreen() : showNormal();
        request.accept();
    });

    setupActions();
    applyPanels();

    auto *close = new QAction(this);
    close->setShortcuts(KStandardShortcut::close());
    connect(close, &QAction::triggered, this, &QWidget::close);
    addAction(close);
    auto *reload = new QAction(this);
    reload->setShortcuts(KStandardShortcut::reload());
    connect(reload, &QAction::triggered, this, &ChatWindow::startLoad);
    addAction(reload);

    m_discard.setSingleShot(true);
    m_discard.setInterval(discardAfter);
    connect(&m_discard, &QTimer::timeout, this, [this] {
        if (!isVisible()) {
            m_page->setLifecycleState(QWebEnginePage::LifecycleState::Discarded);
        }
    });

    // Remember each conversation's window size separately. The size is set on
    // the widget itself before it is first shown: sizing only the native
    // window leaves Qt free to shrink the widget to its size hint on show,
    // and a web view hints almost nothing (a 60 px tall sliver).
    restoreWindowSize();

    // Open the conversation the way a click in the chat list would (see
    // startLoad); fall back to its address if the list doesn't come.
    connect(m_bridge, &PageBridge::listReady, this, [this] {
        if (!m_waitingForList) {
            return;
        }
        m_waitingForList = false;
        m_openFallback.stop();
        tryOpen(0, m_loadGeneration);
    });
    m_openFallback.setSingleShot(true);
    m_openFallback.setInterval(std::chrono::seconds(15));
    connect(&m_openFallback, &QTimer::timeout, this, [this] {
        if (m_waitingForList) {
            m_waitingForList = false;
            m_page->setUrl(QUrl(QStringLiteral("https://www.facebook.com") + m_path));
        }
    });

    startLoad();
}

// In a narrow window Facebook shows one pane at a time, and a conversation
// loaded from its address comes up showing the chat list (with the
// conversation unrendered). Opened from the list instead, Facebook switches
// to the conversation, exactly as for a person clicking it. So: load the chat
// list, then click this conversation's entry once it appears.
void ChatWindow::startLoad()
{
    ++m_loadGeneration; // abandons any attempts still running for an earlier load
    m_waitingForList = true;
    m_openFallback.start();
    m_page->setUrl(QUrl(QStringLiteral("https://www.facebook.com/messages/")));
}

namespace
{
// "Show Chat List (Ctrl+Shift+L)": the button's name, since the toolbar
// shows icons only, and its shortcut.
void updateToolTip(QAction *a)
{
    const QString name = a->text().remove(QLatin1Char('&'));
    a->setToolTip(a->shortcut().isEmpty() ? name : QStringLiteral("%1 (%2)").arg(name, a->shortcut().toString(QKeySequence::NativeText)));
}
}

// The toolbar: [Pin] | [Details] [Chat List] [Top Bar] ········ [Main Window]
// Every button also has a shortcut (the same ones as the main window) and an
// entry in the right-click menu, so the toolbar can be hidden.
void ChatWindow::setupActions()
{
    auto toggle = [this](const QString &icon, const QString &text, const QString &tip, const QKeySequence &key) {
        auto *a = new QAction(QIcon::fromTheme(icon), text, this);
        a->setCheckable(true);
        a->setShortcut(key);
        a->setStatusTip(tip);
        updateToolTip(a);
        addAction(a); // shortcuts work with the toolbar hidden too
        return a;
    };

    m_pinAction = toggle(QStringLiteral("window-pin"),
                         i18nc("@action", "Pin to System Tray"),
                         i18nc("@info:tooltip", "Keep this chat in the system tray"),
                         QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_P));
    connect(m_pinAction, &QAction::triggered, this, [this](bool on) {
        if (!on) {
            m_pins->unpin(m_path);
            return;
        }
        m_bridge->chatName([this](const QString &name) {
            m_pins->pin(m_path, name.isEmpty() ? m_name : name);
        });
    });
    connect(m_pins, &PinnedChats::pinsChanged, this, &ChatWindow::updatePinAction);
    updatePinAction();

    // Dock: a menu button for the side, since the user picks it.
    m_dockLeftAction = new QAction(QIcon::fromTheme(QStringLiteral(MESSY_APP_ID "-dock-left")), i18nc("@action", "Dock to Left Edge"), this);
    m_dockLeftAction->setCheckable(true);
    m_dockLeftAction->setShortcut(QKeySequence(Qt::META | Qt::SHIFT | Qt::ALT | Qt::Key_Left));
    m_dockLeftAction->setStatusTip(i18nc("@info:tooltip", "Keep this chat along the left edge of the screen; maximised windows make room for it"));
    connect(m_dockLeftAction, &QAction::triggered, this, [this] {
        Q_EMIT dockRequested(DockSide::Left);
    });
    m_dockRightAction = new QAction(QIcon::fromTheme(QStringLiteral(MESSY_APP_ID "-dock-right")), i18nc("@action", "Dock to Right Edge"), this);
    m_dockRightAction->setCheckable(true);
    m_dockRightAction->setShortcut(QKeySequence(Qt::META | Qt::SHIFT | Qt::ALT | Qt::Key_Right));
    m_dockRightAction->setStatusTip(i18nc("@info:tooltip", "Keep this chat along the right edge of the screen; maximised windows make room for it"));
    connect(m_dockRightAction, &QAction::triggered, this, [this] {
        Q_EMIT dockRequested(DockSide::Right);
    });
    m_undockAction = new QAction(QIcon::fromTheme(QStringLiteral(MESSY_APP_ID "-chat-window")), i18nc("@action", "Undock"), this);
    m_undockAction->setShortcut(QKeySequence(Qt::META | Qt::SHIFT | Qt::ALT | Qt::Key_Down));
    m_undockAction->setStatusTip(i18nc("@info:tooltip", "Move this chat back into a window of its own"));
    connect(m_undockAction, &QAction::triggered, this, [this] {
        Q_EMIT dockRequested(DockSide::None);
    });
    for (QAction *a : {m_dockLeftAction, m_dockRightAction, m_undockAction}) {
        updateToolTip(a);
        addAction(a);
    }
    auto *dockMenu = new QMenu(this);
    dockMenu->addAction(m_dockLeftAction);
    dockMenu->addAction(m_dockRightAction);
    dockMenu->addSeparator();
    dockMenu->addAction(m_undockAction);
    m_dockAction = new QAction(i18nc("@action", "Dock"), this);
    m_dockAction->setCheckable(true);
    m_dockAction->setMenu(dockMenu);
    // The button only opens the menu; it shows whether the chat is docked.
    connect(m_dockAction, &QAction::triggered, this, [this] {
        m_dockAction->setChecked(isDocked());
    });

    m_detailsAction = toggle(QStringLiteral("sidebar-expand-right"),
                             i18nc("@action", "Show Conversation Details"),
                             i18nc("@info:tooltip", "Show the person's or group's details"),
                             QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_D));
    m_detailsAction->setEnabled(false); // until the conversation has loaded
    connect(m_detailsAction, &QAction::triggered, m_bridge, &PageBridge::setDetailsOpen);
    // Mirrors Facebook's own ⓘ button, whoever presses it.
    connect(m_bridge, &PageBridge::detailsChanged, this, [this](int open) {
        m_detailsAction->setEnabled(open >= 0);
        if (open >= 0) {
            m_detailsAction->setChecked(open == 1);
        }
    });

    const KConfigGroup group = sizeGroup(m_path);
    m_chatListAction = toggle(QStringLiteral("sidebar-expand-left"),
                              i18nc("@action", "Show Chat List"),
                              i18nc("@info:tooltip", "Show the list of chats beside this one"),
                              QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_L));
    m_chatListAction->setChecked(group.readEntry("ShowChatList", false));
    connect(m_chatListAction, &QAction::toggled, this, &ChatWindow::applyPanels);

    m_topBarAction = toggle(QStringLiteral(MESSY_APP_ID "-topbar"),
                            i18nc("@action", "Show Facebook Top Bar"),
                            i18nc("@info:tooltip", "Show Facebook's search and menu bar"),
                            QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_T));
    m_topBarAction->setChecked(group.readEntry("ShowTopBar", false));
    connect(m_topBarAction, &QAction::toggled, this, &ChatWindow::applyPanels);

    m_mainAction = new QAction(QIcon::fromTheme(QStringLiteral(MESSY_APP_ID "-symbolic")), i18nc("@action", "Show in Main Window"), this);
    m_mainAction->setStatusTip(i18nc("@info:tooltip", "Open this chat in Messy's main window"));
    updateToolTip(m_mainAction);
    connect(m_mainAction, &QAction::triggered, this, [this] {
        Q_EMIT openInMainWindowRequested(m_path);
    });

    m_toolBarAction = new QAction(i18nc("@action", "Show Toolbar"), this);
    m_toolBarAction->setCheckable(true);
    m_toolBarAction->setChecked(MessySettings::chatWindowToolBar());
    m_toolBar->setVisible(m_toolBarAction->isChecked());
    connect(m_toolBarAction, &QAction::toggled, this, [this](bool on) {
        m_toolBar->setVisible(on);
        MessySettings::setChatWindowToolBar(on);
        MessySettings::self()->save();
    });

    // Small icons only, like KDE's secondary toolbars; each button's name
    // and shortcut are in its tooltip.
    const int iconSize = style()->pixelMetric(QStyle::PM_SmallIconSize);
    m_toolBar->setIconSize(QSize(iconSize, iconSize));
    m_toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_toolBar->setMovable(false);
    m_toolBar->setFloatable(false);
    m_toolBar->setContextMenuPolicy(Qt::PreventContextMenu);
    m_toolBar->addAction(m_pinAction);
    m_toolBar->addAction(m_dockAction);
    if (auto *button = qobject_cast<QToolButton *>(m_toolBar->widgetForAction(m_dockAction))) {
        button->setPopupMode(QToolButton::InstantPopup);
    }
    m_toolBar->addSeparator();
    m_toolBar->addAction(m_detailsAction);
    m_toolBar->addAction(m_chatListAction);
    m_toolBar->addAction(m_topBarAction);
    auto *spacer = new QWidget(m_toolBar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_toolBar->addWidget(spacer);
    m_toolBar->addAction(m_mainAction);
    updateDockAction();
}

void ChatWindow::applyPanels()
{
    PageBridge::Panels panels;
    panels.hideChatList = !m_chatListAction->isChecked();
    panels.hideTopBar = !m_topBarAction->isChecked();
    panels.closeDetails = true; // once, when the conversation opens
    m_bridge->setPanels(panels);

    KConfigGroup group = sizeGroup(m_path);
    group.writeEntry("ShowChatList", m_chatListAction->isChecked());
    group.writeEntry("ShowTopBar", m_topBarAction->isChecked());
}

void ChatWindow::setDockState(DockSide dockSide, bool dockFull)
{
    m_dockSide = dockSide;
    m_dockFull = dockFull;
    updateDockAction();
}

void ChatWindow::updateDockAction()
{
    const bool docked = isDocked();
    // Docking on a side moves the whole dock there, so the side the dock is
    // on is the one this chat would join.
    const bool room = docked || !m_dockFull;
    m_dockLeftAction->setEnabled(room && !(docked && m_dockSide == DockSide::Left));
    m_dockRightAction->setEnabled(room && !(docked && m_dockSide == DockSide::Right));
    m_dockLeftAction->setChecked(docked && m_dockSide == DockSide::Left);
    m_dockRightAction->setChecked(docked && m_dockSide == DockSide::Right);
    m_undockAction->setEnabled(docked);

    const bool left = m_dockSide == DockSide::Left;
    m_dockAction->setIcon(QIcon::fromTheme(QStringLiteral(MESSY_APP_ID) + (left ? QStringLiteral("-dock-left") : QStringLiteral("-dock-right"))));
    m_dockAction->setChecked(docked);
    if (docked) {
        m_dockAction->setToolTip(i18nc("@info:tooltip", "Docked to the %1 edge of the screen", m_dockSide == DockSide::Left ? i18nc("screen edge", "left") : i18nc("screen edge", "right")));
    } else if (!room) {
        m_dockAction->setToolTip(i18nc("@info:tooltip", "Dock to Screen Edge (the dock already holds two chats)"));
    } else {
        m_dockAction->setToolTip(i18nc("@info:tooltip", "Dock to Screen Edge"));
    }
    setMinimumSize(docked ? QSize(0, 0) : QSize(320, 360));
}

void ChatWindow::updatePinAction()
{
    const bool pinned = m_pins->isPinned(m_path);
    m_pinAction->setChecked(pinned);
    m_pinAction->setIcon(QIcon::fromTheme(pinned ? QStringLiteral("window-unpin") : QStringLiteral("window-pin")));
    m_pinAction->setText(pinned ? i18nc("@action", "Unpin from System Tray") : i18nc("@action", "Pin to System Tray"));
    updateToolTip(m_pinAction);
}

void ChatWindow::restoreWindowSize()
{
    setMinimumSize(320, 360);
    const QSize fallback = MessySettings::chatWindowSize().expandedTo(QSize(440, 680)).boundedTo(QSize(4000, 4000));
    QSize size = sizeGroup(m_path).readEntry("Size", QSize());
    if (!size.isValid() || size.width() < 320 || size.height() < 360) {
        size = fallback;
    }
    resize(size);
}

// The list appears before its entries are drawn, so keep trying: every half
// second for the first three seconds, then also scrolling the list a screen
// at a time to reach older chats. Only after ~15 s is the conversation opened
// by its address (which, in a narrow window, shows the list).
void ChatWindow::tryOpen(int attempt, int generation)
{
    if (generation != m_loadGeneration) {
        return;
    }
    constexpr int maxAttempts = 30;
    const bool scroll = attempt >= 6;
    m_bridge->openThread(
        m_path,
        [this, attempt, generation](bool clicked) {
            if (clicked || generation != m_loadGeneration) {
                return;
            }
            if (attempt + 1 >= maxAttempts) {
                m_page->setUrl(QUrl(QStringLiteral("https://www.facebook.com") + m_path));
                return;
            }
            QTimer::singleShot(500, this, [this, attempt, generation] {
                tryOpen(attempt + 1, generation);
            });
        },
        scroll);
}

void ChatWindow::setName(const QString &name)
{
    m_name = name;
    setWindowTitle(name.isEmpty() ? i18nc("@title:window", "Chat") : name);
}

void ChatWindow::open()
{
    if (m_page->lifecycleState() == QWebEnginePage::LifecycleState::Discarded) {
        // Coming back from a discard: load afresh through the chat list,
        // rather than let the page reload the conversation's address.
        m_page->setLifecycleState(QWebEnginePage::LifecycleState::Active);
        startLoad();
    } else if (m_page->lifecycleState() != QWebEnginePage::LifecycleState::Active) {
        m_page->setLifecycleState(QWebEnginePage::LifecycleState::Active);
    }
    if (isDocked()) {
        QWidget *dock = window();
        dock->show();
        show();
        if (dock->windowHandle()) {
            dock->windowHandle()->requestActivate();
        }
        m_view->setFocus();
        return;
    }
    if (isMinimized()) {
        showNormal();
    }
    show();
    raise();
    KWindowSystem::activateWindow(windowHandle());
    m_view->setFocus();
}

void ChatWindow::saveSize()
{
    if (isDocked() || !isVisible() || isFullScreen() || isMaximized() || width() < 320 || height() < 360) {
        return;
    }
    KConfigGroup group = sizeGroup(m_path);
    group.writeEntry("Size", size());
    // New chat windows start at the size last used.
    MessySettings::setChatWindowSize(size());
    MessySettings::self()->save();
}

void ChatWindow::closeEvent(QCloseEvent *event)
{
    // Closing only hides: the window stays ready for its tray entry. It is
    // freed by the discard timer, or with the app.
    if (isDocked()) {
        // Ctrl+W or Close in a docked chat takes it out of the dock.
        event->ignore();
        Q_EMIT dockCloseRequested();
        return;
    }
    saveSize();
    QWidget::closeEvent(event);
}

void ChatWindow::showEvent(QShowEvent *event)
{
    m_discard.stop();
    if (m_page->lifecycleState() == QWebEnginePage::LifecycleState::Discarded) {
        m_page->setLifecycleState(QWebEnginePage::LifecycleState::Active);
        startLoad();
    } else if (m_page->lifecycleState() != QWebEnginePage::LifecycleState::Active) {
        m_page->setLifecycleState(QWebEnginePage::LifecycleState::Active);
    }
    QWidget::showEvent(event);
}

void ChatWindow::hideEvent(QHideEvent *event)
{
    if (!event->spontaneous()) {
        m_discard.start();
    }
    QWidget::hideEvent(event);
}

void ChatWindow::showContextMenu(const QPoint &pos)
{
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    if (!ContextMenu::addPageEntries(menu, m_view, this)) {
        QAction *reload = menu->addAction(QIcon::fromTheme(QStringLiteral("view-refresh")), i18nc("@action:inmenu", "Reload"));
        connect(reload, &QAction::triggered, this, &ChatWindow::startLoad);
    }
    menu->addSeparator();
    menu->addAction(m_pinAction);
    QMenu *dockMenu = menu->addMenu(m_dockAction->icon(), i18nc("@title:menu", "Dock"));
    dockMenu->addActions(m_dockAction->menu()->actions());
    menu->addAction(m_detailsAction);
    menu->addAction(m_chatListAction);
    menu->addAction(m_topBarAction);
    menu->addSeparator();
    menu->addAction(m_mainAction);
    menu->addAction(m_toolBarAction);
    QAction *diag = menu->addAction(QIcon::fromTheme(QStringLiteral("tools-report-bug")), i18nc("@action:inmenu", "Save Diagnostics Report"));
    connect(diag, &QAction::triggered, this, [this] {
        Diagnostics::save(this, m_view, m_bridge);
    });
    QAction *closeAction = menu->addAction(QIcon::fromTheme(QStringLiteral("window-close")),
                                           isDocked() ? i18nc("@action:inmenu", "Close Chat") : i18nc("@action:inmenu", "Close Window"));
    connect(closeAction, &QAction::triggered, this, &QWidget::close);

    menu->popup(m_view->mapToGlobal(pos));
}

// ---- ChatWindows -----------------------------------------------------------

ChatWindows::ChatWindows(PinnedChats *pins, QObject *parent)
    : QObject(parent)
    , m_pins(pins)
{
    // Pages must go before the web profile does, which is at app exit.
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        saveDock(); // before the chats leave it
        m_restoring = true; // nothing below is the user undocking
        for (const QPointer<ChatWindow> &w : std::as_const(m_windows)) {
            delete w.data();
        }
        m_windows.clear();
        delete m_dock.data();
    });
}

ChatWindows::~ChatWindows()
{
    // Chat windows have no parent widget, so free them (and their pages) here.
    m_restoring = true;
    for (const QPointer<ChatWindow> &w : std::as_const(m_windows)) {
        delete w.data();
    }
    delete m_dock.data();
}

ChatWindow *ChatWindows::window(const QString &path, const QString &name)
{
    const QString key = PinnedChats::normalise(path);
    QPointer<ChatWindow> w = m_windows.value(key);
    if (!w) {
        w = new ChatWindow(key, name, m_pins);
        connect(w, &ChatWindow::openInMainWindowRequested, this, &ChatWindows::openInMainWindowRequested);
        ChatWindow *raw = w;
        connect(w, &ChatWindow::dockRequested, this, [this, raw](DockSide side) {
            side == DockSide::None ? undockWindow(raw, true) : dockWindow(raw, side);
        });
        connect(w, &ChatWindow::dockCloseRequested, this, [this, raw] {
            undockWindow(raw, false);
        });
        m_windows.insert(key, w);
        w->setDockState(m_dock ? m_dock->side() : DockSide::None, m_dock && m_dock->isFull());
    } else if (!name.isEmpty()) {
        w->setName(name);
    }
    return w;
}

void ChatWindows::open(const QString &path, const QString &name)
{
    window(path, name)->open();
}

void ChatWindows::toggle(const QString &path, const QString &name)
{
    ChatWindow *w = window(path, name);
    // A docked chat stays put: clicking its tray entry just focuses it.
    if (!w->isDocked() && w->isVisible() && w->isActiveWindow()) {
        w->close();
    } else {
        w->open();
    }
}

void ChatWindows::applySettings()
{
    for (const QPointer<ChatWindow> &w : std::as_const(m_windows)) {
        if (w) {
            w->findChild<QWebEngineView *>()->setZoomFactor(MessySettings::zoomFactor());
        }
    }
}

// ---- Dock ------------------------------------------------------------------

namespace
{
DockSide sideFromString(const QString &s)
{
    return s == QLatin1String("left") ? DockSide::Left : DockSide::Right;
}

QScreen *screenNamed(const QString &name)
{
    for (QScreen *s : QGuiApplication::screens()) {
        if (s->name() == name) {
            return s;
        }
    }
    return nullptr;
}
}

void ChatWindows::dock(const QString &path, const QString &name, DockSide side)
{
    ChatWindow *w = window(path, name);
    side == DockSide::None ? undockWindow(w, true) : dockWindow(w, side);
}

DockSide ChatWindows::dockSideOf(const QString &path) const
{
    const QPointer<ChatWindow> w = m_windows.value(PinnedChats::normalise(path));
    return w && w->isDocked() && m_dock ? m_dock->side() : DockSide::None;
}

void ChatWindows::dockWindow(ChatWindow *w, DockSide side)
{
    if (!m_dock) {
        // The dock goes on the screen the chat is on.
        QScreen *screen = w->isVisible() ? w->screen() : nullptr;
        if (!screen) {
            screen = screenNamed(MessySettings::dockScreen());
        }
        m_dock = new ChatDock(side, MessySettings::dockWidth(), screen);
        connect(m_dock, &ChatDock::layoutChanged, this, [this] {
            if (!m_restoring) {
                saveDock();
            }
        });
    }
    m_dock->setSide(side); // docking on the other side moves the whole dock
    if (!w->isDocked()) {
        if (m_dock->isFull()) {
            return;
        }
        w->saveSize();
        w->hide();
        m_dock->add(w);
    }
    updateDockStates();
    if (!m_restoring) {
        w->open();
    }
}

void ChatWindows::undockWindow(ChatWindow *w, bool show)
{
    if (!w->isDocked() || !m_dock) {
        if (show) {
            w->open();
        }
        return;
    }
    m_dock->remove(w);
    w->setWindowFlag(Qt::Window, true);
    w->restoreWindowSize();
    updateDockStates();
    if (show) {
        w->open();
    }
}

void ChatWindows::updateDockStates()
{
    const DockSide side = m_dock && !m_dock->chats().isEmpty() ? m_dock->side() : DockSide::None;
    const bool full = m_dock && m_dock->isFull();
    for (const QPointer<ChatWindow> &w : std::as_const(m_windows)) {
        if (w) {
            w->setDockState(side, full);
        }
    }
    Q_EMIT dockChanged();
}

void ChatWindows::saveDock()
{
    QStringList paths;
    if (m_dock) {
        for (QWidget *c : m_dock->chats()) {
            if (auto *w = qobject_cast<ChatWindow *>(c)) {
                paths << w->path();
            }
        }
        MessySettings::setDockSide(m_dock->side() == DockSide::Left ? QStringLiteral("left") : QStringLiteral("right"));
        MessySettings::setDockWidth(m_dock->dockWidth());
        MessySettings::setDockSplit(m_dock->splitSizes());
        if (m_dock->dockScreen()) {
            MessySettings::setDockScreen(m_dock->dockScreen()->name());
        }
    }
    MessySettings::setDockedChats(paths);
    MessySettings::self()->save();
}

void ChatWindows::restoreDock()
{
    const QStringList paths = MessySettings::dockedChats();
    if (paths.isEmpty()) {
        return;
    }
    m_restoring = true;
    const DockSide side = sideFromString(MessySettings::dockSide());
    for (const QString &path : paths.mid(0, ChatDock::maxChats)) {
        dockWindow(window(path, m_pins->name(path)), side);
    }
    if (m_dock) {
        m_dock->setSplitSizes(MessySettings::dockSplit());
    }
    m_restoring = false;
}
