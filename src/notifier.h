// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>

#include <memory>

class KNotification;
class QWebEngineNotification;
class QWebEnginePage;

/// Turns the web app's HTML5 notifications into Plasma notifications, so they
/// follow Do Not Disturb, notification history and per-event settings.
///
/// Notifications belong to the whole profile: any copy of Facebook's app (the
/// main window or a chat window) may be the one that sends them, and clicking
/// one routes that copy. So Messy watches every page to see which one moved.
class Notifier : public QObject
{
    Q_OBJECT
public:
    explicit Notifier(QWebEnginePage *mainPage, QObject *parent = nullptr);

Q_SIGNALS:
    /// Bring forward the window showing this page; null means the main window.
    void activateRequested(QWebEnginePage *page);

private:
    void present(std::unique_ptr<QWebEngineNotification> webNotification);
    void open(const std::shared_ptr<QWebEngineNotification> &webNotification);
    void reply(const std::shared_ptr<QWebEngineNotification> &webNotification, const QString &text);
    void send(QWebEnginePage *page, const QString &textJson);
    void replyUnconfirmed(const QString &chatName, const QString &text);

    QWebEnginePage *m_mainPage;
    QHash<QString, QPointer<KNotification>> m_byTag;
    QHash<QString, qint64> m_recent; // title+text → when last shown
};
