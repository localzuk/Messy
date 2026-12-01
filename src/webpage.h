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

    static void openExternally(const QUrl &url, QWidget *window = nullptr);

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
    QWidget *window() const;

    bool m_isPopup;
};
