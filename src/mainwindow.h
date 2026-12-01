// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <KXmlGuiWindow>

class Notifier;
class PageBridge;
class PinnedChats;
class ChatWindows;
class QMenu;
class QWebEngineView;
class TrayIcon;
class WebPage;

class MainWindow : public KXmlGuiWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

    /// Shows, raises and focuses the window (from the tray, a notification,
    /// a second launch or the global shortcut).
    void activate();
    void toggleVisible();
    bool trayAvailable() const;

protected:
    bool queryClose() override;
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    void setupActions();
    void setupLanguageActions();
    void rebuildLanguageMenu();
    void setSiteLanguage(const QString &code);
    void applySettings();
    void setupConversationActions();
    void applyPanels();
    void updateConversationActions();
    void updateUnread();
    void onTitleChanged(const QString &title);
    void showContextMenu(const QPoint &pos);
    void setZoom(qreal factor);
    void quit();

    QWebEngineView *m_view;
    WebPage *m_page;
    TrayIcon *m_tray;
    Notifier *m_notifier;
    bool m_quitting = false;
    bool m_signedIn = false;
    PageBridge *m_bridge;
    PinnedChats *m_pins;
    ChatWindows *m_chatWindows;
    int m_titleUnread = 0;
    int m_listUnread = -1; // -1 until the chat list has been read
    QMenu *m_languageMenu = nullptr;
};
