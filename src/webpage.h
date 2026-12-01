// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QWebEnginePage>

class QWebEnginePermission;
class QWebEngineNewWindowRequest;

/// Keeps the app on Messenger: messaging and sign-in stay in-app, everything
/// else opens in the user's default browser. Also answers permission requests.
class WebPage : public QWebEnginePage
{
    Q_OBJECT
public:
    explicit WebPage(QObject *parent = nullptr, bool isPopup = false);
    ~WebPage() override;

    /// Hands a link to the user's browser or mail client. Only http, https
    /// and mailto are passed on; other schemes (file:, smb:, app handlers)
    /// are dropped, as a page should not be able to launch local programs.
    static void openExternally(const QUrl &url, QWidget *window = nullptr);
    static bool canOpenExternally(const QUrl &url);

    /// Every page showing Facebook's app (the main window and chat windows,
    /// not call popups). Notifications are shared by all of them.
    static QList<WebPage *> appPages();

    /// The window that shows this page.
    QWidget *window() const;

Q_SIGNALS:
    /// A popup that never showed anything in-app was redirected outside; the
    /// popup window should close itself.
    void popupLeftApp();

protected:
    bool acceptNavigationRequest(const QUrl &url, NavigationType type, bool isMainFrame) override;
    void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel, const QString &, int, const QString &) override;

private:
    void onPermissionRequested(QWebEnginePermission permission);
    void onNewWindowRequested(QWebEngineNewWindowRequest &request);

    bool m_isPopup;
};
