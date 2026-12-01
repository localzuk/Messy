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
class Notifier : public QObject
{
    Q_OBJECT
public:
    explicit Notifier(QWebEnginePage *page, QObject *parent = nullptr);

Q_SIGNALS:
    /// The user clicked a notification; the main window should come forward.
    void activateRequested();

private:
    void present(std::unique_ptr<QWebEngineNotification> webNotification);
    void reply(const std::shared_ptr<QWebEngineNotification> &webNotification, const QString &text);

    QWebEnginePage *m_page;
    QHash<QString, QPointer<KNotification>> m_byTag;
    QHash<QString, qint64> m_recent; // title+text → when last shown
};
