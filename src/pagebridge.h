// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>

#include <functional>

class QWebEnginePage;

/// Talks to messy.js inside the page: hides panels around a conversation and
/// reports which conversations are unread.
class PageBridge : public QObject
{
    Q_OBJECT
public:
    explicit PageBridge(QWebEnginePage *page, QObject *parent = nullptr);

    struct Panels {
        bool hideChatList = false;
        bool hideTopBar = false;
        bool closeDetails = false; // close the details card whenever a chat opens
        bool operator==(const Panels &) const = default;
    };
    void setPanels(const Panels &panels);

    /// Opens or closes the details card with Facebook's own button.
    void setDetailsOpen(bool open);

    /// Structure-only page snapshot as JSON (see messy.js diagnostics()).
    void diagnostics(const std::function<void(const QString &)> &callback);

    /// Name of the open conversation, as Facebook labels it.
    void chatName(const std::function<void(const QString &)> &callback);

    /// Opens a conversation inside Facebook's app by clicking its entry in the
    /// chat list (no page reload). Reports false when it isn't listed.
    /// With scroll, scrolls the chat list one screen when the entry isn't
    /// drawn yet, so that a retry can find older chats.
    void openThread(const QString &path, const std::function<void(bool)> &callback, bool scroll = false);

    QStringList unreadThreads() const
    {
        return m_unread;
    }
    bool inThread() const
    {
        return m_inThread;
    }
    QString path() const
    {
        return m_path;
    }
    /// -1 unknown (no conversation open), 0 closed, 1 open.
    int detailsOpen() const
    {
        return m_details;
    }

Q_SIGNALS:
    /// Paths (/messages/t/123/) of unread conversations in the chat list.
    void unreadChanged(const QStringList &threads);
    void threadChanged(bool inThread, const QString &path);
    void detailsChanged(int open);
    /// The chat list has appeared; sent once per page load.
    void listReady();

private:
    void installScript();
    QString configJson() const;
    void poll();

    QWebEnginePage *m_page;
    QString m_source;
    Panels m_panels;
    QTimer m_poll;
    QStringList m_unread;
    bool m_haveList = false;
    bool m_listSeenThisLoad = false;
    bool m_inThread = false;
    QString m_path;
    int m_details = -1;
};
