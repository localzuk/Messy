// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include <functional>

#include "chatdock.h"

class KStatusNotifierItem;

/// Conversations pinned to the system tray. Each gets its own tray entry that
/// opens it in the compact chat window. Pins are kept in messyrc.
class PinnedChats : public QObject
{
    Q_OBJECT
public:
    explicit PinnedChats(QObject *parent = nullptr);

    /// "/messages/t/123/" and "/messages/t/123" are the same conversation.
    static QString normalise(const QString &path);

    bool isPinned(const QString &path) const;
    QString name(const QString &path) const;
    void pin(const QString &path, const QString &name);
    void unpin(const QString &path);

    /// Marks which pinned chats have unread messages.
    void setUnread(const QStringList &threads);
    /// Redraws the icons, e.g. after the colour scheme changed.
    void refreshIcons();

    /// Where a chat is docked, for the tray menus' Dock entries.
    void setDockSideProvider(std::function<DockSide(const QString &)> provider)
    {
        m_dockSide = std::move(provider);
    }

Q_SIGNALS:
    void openRequested(const QString &path, const QString &name);
    void pinsChanged();
    /// DockSide::None: undock.
    void dockRequested(const QString &path, const QString &name, DockSide side);

private:
    struct Chat {
        QString path;
        QString name;
        KStatusNotifierItem *item = nullptr;
        bool unread = false;
    };

    void load();
    void save();
    void createItem(Chat &chat);
    void updateItem(Chat &chat);
    Chat *find(const QString &path);
    const Chat *find(const QString &path) const;

    QList<Chat> m_chats;
    std::function<DockSide(const QString &)> m_dockSide;
};
