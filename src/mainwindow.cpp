// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "mainwindow.h"

#include "config-messy.h"
#include "chatwindow.h"
#include "contextmenu.h"
#include "diagnostics.h"
#include "downloads.h"
#include "messysettings.h"
#include "notifier.h"
#include "pagebridge.h"
#include "pinnedchats.h"
#include "settingsdialog.h"
#include "sitelanguage.h"
#include "trayicon.h"
#include "urlpolicy.h"
#include "webpage.h"
#include "webprofile.h"

#include <KActionCollection>
#include <KGlobalAccel>
#include <KLocalizedString>
#include <KMessageBox>
#include <KActionMenu>
#include <KNotifyConfigWidget>
#include <KStandardAction>
#include <KStandardActions>
#include <KToggleAction>
#include <KToggleFullScreenAction>
#include <KWindowConfig>
#include <KWindowSystem>

#include <QApplication>
#include <QActionGroup>
#include <QClipboard>
#include <QToolButton>
#include <QCloseEvent>
#include <QMenu>
#include <QMenuBar>
#include <QRegularExpression>
#include <QTimer>
#include <QNetworkCookie>
#include <QWebEngineContextMenuRequest>
#include <QWebEngineCookieStore>
#include <QWebEngineProfile>
#include <QWebEngineFullScreenRequest>
#include <QWebEngineView>

MainWindow::MainWindow(QWidget *parent)
    : KXmlGuiWindow(parent)
    , m_view(new QWebEngineView(this))
    , m_page(new WebPage(m_view))
    , m_tray(new TrayIcon(this, this))
    , m_notifier(new Notifier(m_page, this))
    , m_bridge(new PageBridge(m_page, this))
    , m_pins(new PinnedChats(this))
    , m_chatWindows(new ChatWindows(m_pins, this))
{
    // Hiding to the tray must not end the app; quitting is explicit (see queryClose).
    qApp->setQuitOnLastWindowClosed(false);

    Downloads::install(WebProfile::instance());
    WebProfile::applySettings();

    // Paint the empty page in the Plasma colour scheme instead of flashing white.
    m_page->setBackgroundColor(palette().window().color());
    m_view->setPage(m_page);
    m_view->setZoomFactor(MessySettings::zoomFactor());
    m_view->setContextMenuPolicy(Qt::CustomContextMenu);
    setCentralWidget(m_view);

    connect(m_view, &QWidget::customContextMenuRequested, this, &MainWindow::showContextMenu);
    connect(m_page, &QWebEnginePage::titleChanged, this, &MainWindow::onTitleChanged);
    connect(m_page, &QWebEnginePage::fullScreenRequested, this, [this](QWebEngineFullScreenRequest request) {
        KToggleFullScreenAction::setFullScreen(this, request.toggleOn());
        request.accept();
    });
    // A notification can belong to a chat window's copy of Facebook's app;
    // bring that window forward when it's the one that moved.
    connect(m_notifier, &Notifier::activateRequested, this, [this](QWebEnginePage *page) {
        if (page && page != m_page) {
            for (QWidget *w = QWebEngineView::forPage(page); w; w = w->parentWidget()) {
                if (auto *chat = qobject_cast<ChatWindow *>(w)) {
                    chat->open();
                    return;
                }
            }
        }
        activate();
    });
    connect(m_tray, &TrayIcon::quitRequested, this, [this] {
        m_quitting = true;
    });

    connect(m_bridge, &PageBridge::unreadChanged, this, [this](const QStringList &threads) {
        m_listUnread = threads.size();
        m_pins->setUnread(threads);
        updateUnread();
    });
    connect(m_bridge, &PageBridge::threadChanged, this, &MainWindow::updateConversationActions);
    connect(m_bridge, &PageBridge::detailsChanged, this, [this](int open) {
        // Follow Facebook's own ⓘ button, whoever pressed it.
        QAction *details = actionCollection()->action(QStringLiteral("show_details"));
        details->setEnabled(open >= 0);
        if (open >= 0) {
            QSignalBlocker block(details);
            details->setChecked(open == 1);
        }
    });
    // Pinned tray entries open their chat in its own window; clicking again
    // while it's in front hides it.
    connect(m_pins, &PinnedChats::openRequested, m_chatWindows, &ChatWindows::toggle);
    connect(m_pins, &PinnedChats::dockRequested, m_chatWindows, &ChatWindows::dock);
    m_pins->setDockSideProvider([this](const QString &path) {
        return m_chatWindows->dockSideOf(path);
    });
    // Chats that were docked at the last quit go back to the dock.
    QTimer::singleShot(0, m_chatWindows, &ChatWindows::restoreDock);
    connect(m_chatWindows, &ChatWindows::openInMainWindowRequested, this, [this](const QString &path) {
        m_bridge->openThread(path, [this, path](bool done) {
            if (!done) {
                m_page->setUrl(QUrl(QStringLiteral("https://www.facebook.com") + path));
            }
        });
        activate();
    });
    connect(m_pins, &PinnedChats::pinsChanged, this, &MainWindow::updateConversationActions);

    // Facebook's session cookie tells whether the account language applies.
    QWebEngineCookieStore *cookies = WebProfile::instance()->cookieStore();
    connect(cookies, &QWebEngineCookieStore::cookieAdded, this, [this](const QNetworkCookie &c) {
        if (c.name() == "c_user" && c.domain().endsWith(QLatin1String("facebook.com"))) {
            m_signedIn = true;
        }
    });
    connect(cookies, &QWebEngineCookieStore::cookieRemoved, this, [this](const QNetworkCookie &c) {
        if (c.name() == "c_user" && c.domain().endsWith(QLatin1String("facebook.com"))) {
            m_signedIn = false;
        }
    });
    cookies->loadAllCookies();

    setupActions();
    setupLanguageActions();
    setupConversationActions();
    // A web view has almost no size hint, so never let the window shrink to it.
    setMinimumSize(480, 360);
    setupGUI(Keys | Save | Create);
    // setupGUI() shrinks a hidden window to its size hint unless a size was
    // saved, so give first launches a usable default and keep any saved size.
    KConfigGroup state = stateConfigGroup();
    if (!KWindowConfig::hasSavedWindowSize(state)) {
        resize(1100, 760);
    }
    // setupGUI restores the saved menubar state; keep the toggle in step with it.
    if (QAction *a = actionCollection()->action(KStandardActions::name(KStandardActions::ShowMenubar))) {
        a->setChecked(menuBar()->isVisible());
    }

    applySettings();
    applyPanels();
    updateConversationActions();

    // The language cookie is written asynchronously; start loading once the
    // store confirms it, so the first page isn't served in a guessed language.
    auto loaded = std::make_shared<bool>(false);
    auto load = [this, loaded] {
        if (!*loaded) {
            *loaded = true;
            m_page->setUrl(UrlPolicy::chatsUrl());
        }
    };
    const QByteArray wanted = SiteLanguage::effective().toUtf8();
    connect(cookies, &QWebEngineCookieStore::cookieAdded, this, [load, wanted](const QNetworkCookie &c) {
        if (c.name() == "locale" && c.value() == wanted) {
            load();
        }
    });
    QTimer::singleShot(400, this, load); // already stored from an earlier run
}

void MainWindow::setupActions()
{
    KActionCollection *ac = actionCollection();

    KStandardActions::quit(this, &MainWindow::quit, ac);
    KStandardActions::preferences(
        this,
        [this] {
            if (KConfigDialog::showDialog(SettingsDialog::name)) {
                return;
            }
            auto *dialog = new SettingsDialog(this);
            connect(dialog, &KConfigDialog::settingsChanged, this, &MainWindow::applySettings);
            dialog->show();
        },
        ac);
    KStandardActions::configureNotifications(
        this,
        [this] {
            KNotifyConfigWidget::configure(this);
        },
        ac);
    KStandardAction::showMenubar(
        this,
        [this](bool show) {
            menuBar()->setVisible(show);
        },
        ac);
    KStandardAction::fullScreen(
        this,
        [this](bool on) {
            KToggleFullScreenAction::setFullScreen(this, on);
        },
        this,
        ac);

    KStandardActions::redisplay(m_view, &QWebEngineView::reload, ac);
    KStandardActions::zoomIn(
        this,
        [this] {
            setZoom(m_view->zoomFactor() + 0.1);
        },
        ac);
    KStandardActions::zoomOut(
        this,
        [this] {
            setZoom(m_view->zoomFactor() - 0.1);
        },
        ac);
    KStandardActions::actualSize(
        this,
        [this] {
            setZoom(1.0);
        },
        ac);

    KStandardActions::back(m_view, &QWebEngineView::back, ac);
    KStandardActions::forward(m_view, &QWebEngineView::forward, ac);

    QAction *chats = ac->addAction(QStringLiteral("go_chats"));
    chats->setText(i18nc("@action", "Chats"));
    chats->setIcon(QIcon::fromTheme(QStringLiteral("go-home")));
    ac->setDefaultShortcuts(chats, KStandardShortcut::home());
    connect(chats, &QAction::triggered, this, [this] {
        m_page->setUrl(UrlPolicy::chatsUrl());
    });

    QAction *openInBrowser = ac->addAction(QStringLiteral("open_in_browser"));
    openInBrowser->setText(i18nc("@action", "Open in Web Browser"));
    openInBrowser->setIcon(QIcon::fromTheme(QStringLiteral("internet-web-browser")));
    connect(openInBrowser, &QAction::triggered, this, [this] {
        WebPage::openExternally(m_page->url(), this);
    });

    QAction *diag = ac->addAction(QStringLiteral("save_diagnostics"));
    diag->setText(i18nc("@action", "Save Diagnostics Report"));
    diag->setIcon(QIcon::fromTheme(QStringLiteral("tools-report-bug")));
    connect(diag, &QAction::triggered, this, [this] {
        Diagnostics::save(this, m_view, m_bridge);
    });

    QAction *toggle = ac->addAction(QStringLiteral("toggle_window"));
    toggle->setText(i18nc("@action", "Show/Hide Messy Window"));
    toggle->setIcon(QIcon::fromTheme(QStringLiteral("window")));
    connect(toggle, &QAction::triggered, this, &MainWindow::toggleVisible);
    KGlobalAccel::setGlobalShortcut(toggle, QList<QKeySequence>{}); // user assigns it in System Settings

    ContextMenu::setupPageActions(m_view);
}

void MainWindow::setupLanguageActions()
{
    KActionCollection *ac = actionCollection();

    // Facebook Language
    //   ● System Language (English (United Kingdom))
    //   ○ <other desktop languages and the current choice: one click away>
    //   ─────────
    //   Americas            ▸
    //   Southern Europe     ▸   ... (4–15 languages per region)
    auto *menuAction = new KActionMenu(QIcon::fromTheme(QStringLiteral("preferences-desktop-locale")), i18nc("@action", "Facebook Language"), this);
    menuAction->setPopupMode(QToolButton::InstantPopup);
    ac->addAction(QStringLiteral("site_language"), menuAction);
    m_languageMenu = menuAction->menu();
    connect(m_languageMenu, &QMenu::aboutToShow, this, &MainWindow::rebuildLanguageMenu);
    rebuildLanguageMenu();

    QAction *account = ac->addAction(QStringLiteral("account_language"));
    account->setText(i18nc("@action", "Facebook Account Language…"));
    account->setIcon(QIcon::fromTheme(QStringLiteral("preferences-desktop-locale")));
    connect(account, &QAction::triggered, this, [this] {
        m_page->setUrl(QUrl(SiteLanguage::accountSettingsUrl()));
        activate();
    });
}

// Rebuilt on each opening so the quick picks and check marks follow the
// current choice and any change to the desktop languages.
void MainWindow::rebuildLanguageMenu()
{
    QMenu *menu = m_languageMenu;
    menu->clear();
    qDeleteAll(menu->findChildren<QMenu *>(Qt::FindDirectChildrenOnly));
    qDeleteAll(menu->findChildren<QActionGroup *>(Qt::FindDirectChildrenOnly));

    const QString chosen = MessySettings::siteLanguage();
    auto *group = new QActionGroup(menu);
    group->setExclusive(true);

    QHash<QString, QString> names;
    for (const SiteLanguage::Language &l : SiteLanguage::all()) {
        names.insert(l.code, l.name);
    }

    auto addLanguage = [this, group, chosen](QMenu *to, const QString &code, const QString &text) {
        QAction *a = to->addAction(text);
        a->setCheckable(true);
        a->setChecked(!chosen.isEmpty() && code == chosen);
        group->addAction(a);
        connect(a, &QAction::triggered, this, [this, code] {
            setSiteLanguage(code);
        });
        return a;
    };

    // Following the system is its own choice, so it stays checked even if the
    // same language is listed below.
    QAction *system = addLanguage(menu,
                                  QString(),
                                  i18nc("@item:inmenu %1 is a language name", "System Language (%1)", names.value(SiteLanguage::systemDefault())));
    system->setChecked(chosen.isEmpty());

    QStringList quick = SiteLanguage::preferred();
    quick.removeAll(SiteLanguage::systemDefault());
    if (!chosen.isEmpty() && !quick.contains(chosen) && chosen != SiteLanguage::systemDefault()) {
        quick.prepend(chosen);
    }
    for (const QString &code : std::as_const(quick)) {
        if (names.contains(code)) {
            addLanguage(menu, code, names.value(code));
        }
    }
    // With the system language chosen explicitly, show it as a plain entry too.
    if (chosen == SiteLanguage::systemDefault()) {
        addLanguage(menu, chosen, names.value(chosen));
    }

    menu->addSection(i18nc("@title:menu", "All Languages"));
    for (const auto &[region, title] : SiteLanguage::regions()) {
        auto *sub = new QMenu(title, menu);
        for (const SiteLanguage::Language &l : SiteLanguage::all()) {
            if (l.region == region) {
                addLanguage(sub, l.code, l.name);
            }
        }
        // Point the way to the selected language.
        if (!chosen.isEmpty()) {
            for (const SiteLanguage::Language &l : SiteLanguage::all()) {
                if (l.region == region && l.code == chosen) {
                    sub->setIcon(QIcon::fromTheme(QStringLiteral("checkmark")));
                }
            }
        }
        menu->addMenu(sub);
    }
}

void MainWindow::setSiteLanguage(const QString &code)
{
    MessySettings::setSiteLanguage(code);
    MessySettings::self()->save();
    SiteLanguage::apply(WebProfile::instance());

    if (!m_signedIn) {
        // Give the cookie store a moment to take the new locale first.
        QTimer::singleShot(300, m_page, [page = m_page] {
            page->triggerAction(QWebEnginePage::ReloadAndBypassCache);
        });
        return;
    }
    // Signed in, Facebook shows the account's language whatever the browser asks for.
    const auto answer = KMessageBox::questionTwoActions(this,
                                                        i18nc("@info",
                                                              "You're signed in, so Facebook uses the language set in your account. "
                                                              "Messy will use this language when you're signed out.\n\n"
                                                              "Open Facebook's language settings to change it for your account?"),
                                                        i18nc("@title:window", "Facebook Language"),
                                                        KGuiItem(i18nc("@action:button", "Open Language Settings"), QStringLiteral("preferences-desktop-locale")),
                                                        KStandardGuiItem::cancel());
    if (answer == KMessageBox::PrimaryAction) {
        m_page->setUrl(QUrl(SiteLanguage::accountSettingsUrl()));
    }
}

void MainWindow::applySettings()
{
    WebProfile::applySettings();
    m_tray->setVisible(MessySettings::showTrayIcon());
    if (m_tray->isVisible()) {
        m_tray->addMenuAction(actionCollection()->action(KStandardActions::name(KStandardActions::Preferences)));
    }
    m_tray->setUnreadCount(m_tray->unreadCount()); // re-sends the task manager badge
    if (!m_tray->isVisible() && !isVisible()) {
        activate(); // never leave the app running with no way to reach it
    }
}

void MainWindow::onTitleChanged(const QString &title)
{
    // Facebook's "(N)" counts new-message alerts since the window was last
    // looked at, and resets on focus. It's only a fallback until the chat
    // list has been read (see PageBridge).
    static const QRegularExpression unreadRe(QStringLiteral("^\\((\\d+)\\)"));
    const auto match = unreadRe.match(title);
    m_titleUnread = match.hasMatch() ? match.captured(1).toInt() : 0;
    updateUnread();
}

void MainWindow::updateUnread()
{
    const int unread = m_listUnread >= 0 ? m_listUnread : m_titleUnread;
    m_tray->setUnreadCount(unread);
    setCaption(unread > 0 ? i18ncp("@title:window", "%1 unread chat", "%1 unread chats", unread) : QString());
}

void MainWindow::setupConversationActions()
{
    KActionCollection *ac = actionCollection();

    auto addToggle = [this, ac](const char *name, const QString &text, const char *icon, const QKeySequence &key, bool checked) {
        auto *a = new KToggleAction(QIcon::fromTheme(QLatin1String(icon)), text, this);
        ac->addAction(QLatin1String(name), a);
        ac->setDefaultShortcut(a, key);
        a->setChecked(checked);
        return a;
    };

    auto *chatList = addToggle("show_chat_list", i18nc("@action", "Show Chat List"), "sidebar-expand-left", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_L), MessySettings::showChatList());
    chatList->setToolTip(i18nc("@info:tooltip", "Show the list of chats beside an open conversation"));
    connect(chatList, &QAction::toggled, this, [this](bool on) {
        MessySettings::setShowChatList(on);
        MessySettings::self()->save();
        applyPanels();
    });

    // Not a stored setting: it mirrors Facebook's own ⓘ button, which
    // Facebook remembers itself.
    auto *details = addToggle("show_details", i18nc("@action", "Show Conversation Details"), "sidebar-expand-right", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_D), true);
    details->setToolTip(i18nc("@info:tooltip", "Show the card with the person's or group's details"));
    details->setEnabled(false);
    connect(details, &QAction::toggled, this, [this](bool on) {
        m_bridge->setDetailsOpen(on);
    });

    auto *topBar = addToggle("show_top_bar", i18nc("@action", "Show Facebook Top Bar"), MESSY_APP_ID "-topbar", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_T), MessySettings::showTopBar());
    connect(topBar, &QAction::toggled, this, [this](bool on) {
        MessySettings::setShowTopBar(on);
        MessySettings::self()->save();
        applyPanels();
    });

    QAction *chatWindow = ac->addAction(QStringLiteral("chat_window"));
    chatWindow->setText(i18nc("@action", "Open Chat in New Window"));
    chatWindow->setIcon(QIcon::fromTheme(QStringLiteral(MESSY_APP_ID "-chat-window")));
    chatWindow->setToolTip(i18nc("@info:tooltip", "Show only this conversation, in a window of its own"));
    ac->setDefaultShortcut(chatWindow, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N));
    connect(chatWindow, &QAction::triggered, this, [this] {
        const QString path = m_bridge->path();
        m_bridge->chatName([this, path](const QString &name) {
            m_chatWindows->open(path, name);
        });
    });

    auto *pin = addToggle("pin_chat", i18nc("@action", "Pin Chat to System Tray"), "window-pin", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_P), false);
    pin->setToolTip(i18nc("@info:tooltip", "Give this conversation its own system tray entry that opens it in its own window"));
    connect(pin, &QAction::triggered, this, [this](bool on) {
        const QString path = m_bridge->path();
        if (!on) {
            m_pins->unpin(path);
            return;
        }
        m_bridge->chatName([this, path](const QString &name) {
            m_pins->pin(path, name);
        });
    });
}

void MainWindow::updateConversationActions()
{
    KActionCollection *ac = actionCollection();
    const bool inThread = m_bridge->inThread();
    QAction *pin = ac->action(QStringLiteral("pin_chat"));
    ac->action(QStringLiteral("chat_window"))->setEnabled(inThread);
    pin->setEnabled(inThread);
    QSignalBlocker block(pin);
    pin->setChecked(inThread && m_pins->isPinned(m_bridge->path()));
}

void MainWindow::applyPanels()
{
    PageBridge::Panels panels;
    panels.hideChatList = !MessySettings::showChatList();
    panels.hideTopBar = !MessySettings::showTopBar();
    m_bridge->setPanels(panels);
}

void MainWindow::changeEvent(QEvent *event)
{
    // Tray artwork is drawn in the colour scheme's colours; redraw on change.
    if (event->type() == QEvent::PaletteChange) {
        m_tray->refresh();
        m_pins->refreshIcons();
    }
    KXmlGuiWindow::changeEvent(event);
}

void MainWindow::setZoom(qreal factor)
{
    factor = qBound(0.25, factor, 5.0);
    m_view->setZoomFactor(factor);
    MessySettings::setZoomFactor(factor);
    MessySettings::self()->save();
    m_chatWindows->applySettings();
}

void MainWindow::showContextMenu(const QPoint &pos)
{
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    KActionCollection *ac = actionCollection();

    if (!ContextMenu::addPageEntries(menu, m_view, this)) {
        menu->addAction(ac->action(KStandardActions::name(KStandardActions::Back)));
        menu->addAction(ac->action(KStandardActions::name(KStandardActions::Forward)));
        menu->addAction(ac->action(KStandardActions::name(KStandardActions::Redisplay)));
        menu->addSeparator();
        menu->addAction(ac->action(QStringLiteral("site_language")));
    }

    if (m_bridge->inThread()) {
        menu->addSeparator();
        menu->addAction(ac->action(QStringLiteral("chat_window")));
        menu->addAction(ac->action(QStringLiteral("pin_chat")));
        menu->addAction(ac->action(QStringLiteral("show_chat_list")));
        menu->addAction(ac->action(QStringLiteral("show_details")));
    }

    if (!menuBar()->isVisible()) {
        menu->addSeparator();
        menu->addAction(ac->action(KStandardActions::name(KStandardActions::ShowMenubar)));
    }

    menu->addSeparator();
    menu->addAction(ac->action(QStringLiteral("save_diagnostics")));

    menu->popup(m_view->mapToGlobal(pos));
}

bool MainWindow::trayAvailable() const
{
    return m_tray->isVisible();
}

void MainWindow::activate()
{
    if (isMinimized()) {
        showNormal();
    }
    show();
    raise();
    KWindowSystem::activateWindow(windowHandle());
    m_view->setFocus();
}

void MainWindow::toggleVisible()
{
    if (isVisible() && isActiveWindow() && trayAvailable()) {
        hide();
    } else {
        activate();
    }
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    // The close button and Alt+F4 arrive from the compositor (spontaneous) and
    // may hide to the tray. A close the app itself asks for, as part of
    // QCoreApplication::quit() over D-Bus or at logout, must really close:
    // Qt 6 cancels the quit if a window refuses.
    if (!event->spontaneous()) {
        m_quitting = true;
    }
    KXmlGuiWindow::closeEvent(event);
}

bool MainWindow::queryClose()
{
    if (m_quitting || qApp->isSavingSession()) {
        return true;
    }
    if (MessySettings::closeToTray() && trayAvailable()) {
        hide();
        return false;
    }
    m_quitting = true;
    QTimer::singleShot(0, qApp, &QCoreApplication::quit);
    return true;
}

void MainWindow::quit()
{
    m_quitting = true;
    close();
    QCoreApplication::quit();
}
