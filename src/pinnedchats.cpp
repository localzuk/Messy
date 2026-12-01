// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "pinnedchats.h"

#include "config-messy.h"
#include "trayart.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>
#include <KStatusNotifierItem>

#include <QCryptographicHash>
#include <QMenu>

namespace
{
KConfigGroup group()
{
    return KSharedConfig::openConfig()->group(QStringLiteral("PinnedChats"));
}
}

PinnedChats::PinnedChats(QObject *parent)
    : QObject(parent)
{
    load();
}

QString PinnedChats::normalise(const QString &path)
{
    QString p = path.trimmed();
    if (!p.endsWith(QLatin1Char('/'))) {
        p += QLatin1Char('/');
    }
    return p;
}

void PinnedChats::load()
{
    const KConfigGroup g = group();
    for (const QString &path : g.keyList()) {
        Chat chat{normalise(path), g.readEntry(path, QString())};
        createItem(chat);
        m_chats.append(chat);
    }
}

void PinnedChats::save()
{
    KConfigGroup g = group();
    g.deleteGroup();
    KConfigGroup fresh = group();
    for (const Chat &c : std::as_const(m_chats)) {
        fresh.writeEntry(c.path, c.name);
    }
    fresh.sync();
}

PinnedChats::Chat *PinnedChats::find(const QString &path)
{
    const QString p = normalise(path);
    for (Chat &c : m_chats) {
        if (c.path == p) {
            return &c;
        }
    }
    return nullptr;
}

const PinnedChats::Chat *PinnedChats::find(const QString &path) const
{
    return const_cast<PinnedChats *>(this)->find(path);
}

bool PinnedChats::isPinned(const QString &path) const
{
    return find(path) != nullptr;
}

QString PinnedChats::name(const QString &path) const
{
    const Chat *c = find(path);
    return c ? c->name : QString();
}

void PinnedChats::pin(const QString &path, const QString &name)
{
    if (Chat *existing = find(path)) {
        existing->name = name;
        updateItem(*existing);
    } else {
        Chat chat{normalise(path), name};
        createItem(chat);
        m_chats.append(chat);
    }
    save();
    Q_EMIT pinsChanged();
}

void PinnedChats::unpin(const QString &path)
{
    const QString p = normalise(path);
    for (int i = 0; i < m_chats.size(); ++i) {
        if (m_chats.at(i).path == p) {
            m_chats.at(i).item->deleteLater();
            m_chats.removeAt(i);
            break;
        }
    }
    save();
    Q_EMIT pinsChanged();
}

void PinnedChats::createItem(Chat &chat)
{
    // A stable id per conversation lets Plasma remember where the user put it.
    const QByteArray hash = QCryptographicHash::hash(chat.path.toUtf8(), QCryptographicHash::Sha1).toHex().left(10);
    auto *item = new KStatusNotifierItem(QStringLiteral(MESSY_APP_ID "-chat-") + QString::fromLatin1(hash), this);
    item->setCategory(KStatusNotifierItem::Communications);
    item->setStandardActionsEnabled(false); // no second Quit entry per chat

    const QString path = chat.path;
    auto *menu = new QMenu();
    menu->addAction(QIcon::fromTheme(QStringLiteral("window-new")), i18nc("@action:inmenu", "Open Chat"), this, [this, path] {
        Q_EMIT openRequested(path, name(path));
    });
    menu->addSeparator();
    QAction *left = menu->addAction(QIcon::fromTheme(QStringLiteral(MESSY_APP_ID "-dock-left")), i18nc("@action:inmenu", "Dock to Left Edge"), this, [this, path] {
        Q_EMIT dockRequested(path, name(path), DockSide::Left);
    });
    QAction *right = menu->addAction(QIcon::fromTheme(QStringLiteral(MESSY_APP_ID "-dock-right")), i18nc("@action:inmenu", "Dock to Right Edge"), this, [this, path] {
        Q_EMIT dockRequested(path, name(path), DockSide::Right);
    });
    QAction *undock = menu->addAction(QIcon::fromTheme(QStringLiteral(MESSY_APP_ID "-chat-window")), i18nc("@action:inmenu", "Undock"), this, [this, path] {
        Q_EMIT dockRequested(path, name(path), DockSide::None);
    });
    for (QAction *a : {left, right}) {
        a->setCheckable(true);
    }
    connect(menu, &QMenu::aboutToShow, this, [this, path, left, right, undock] {
        const DockSide side = m_dockSide ? m_dockSide(path) : DockSide::None;
        left->setChecked(side == DockSide::Left);
        right->setChecked(side == DockSide::Right);
        undock->setVisible(side != DockSide::None);
    });
    menu->addSeparator();
    menu->addAction(QIcon::fromTheme(QStringLiteral("window-unpin")), i18nc("@action:inmenu", "Unpin from System Tray"), this, [this, path] {
        unpin(path);
    });
    item->setContextMenu(menu);

    // Without an associated window a left click is ours to handle.
    connect(item, &KStatusNotifierItem::activateRequested, this, [this, path] {
        Q_EMIT openRequested(path, name(path));
    });

    chat.item = item;
    updateItem(chat);
}

void PinnedChats::updateItem(Chat &chat)
{
    KStatusNotifierItem *item = chat.item;
    const QString title = chat.name.isEmpty() ? i18n("Pinned Chat") : chat.name;
    item->setTitle(title);
    item->setIconByPixmap(TrayArt::monogram(chat.name, chat.unread));
    item->setStatus(chat.unread ? KStatusNotifierItem::NeedsAttention : KStatusNotifierItem::Active);
    if (chat.unread) {
        item->setAttentionIconByPixmap(TrayArt::monogram(chat.name, true));
    }
    item->setToolTip(TrayArt::monogram(chat.name, false),
                     title,
                     chat.unread ? i18nc("@info:tooltip", "Unread messages") : i18nc("@info:tooltip", "Pinned conversation"));
}

void PinnedChats::setUnread(const QStringList &threads)
{
    QStringList normalised;
    for (const QString &t : threads) {
        normalised << normalise(t);
    }
    for (Chat &c : m_chats) {
        const bool unread = normalised.contains(c.path);
        if (unread != c.unread) {
            c.unread = unread;
            updateItem(c);
        }
    }
}

void PinnedChats::refreshIcons()
{
    for (Chat &c : m_chats) {
        updateItem(c);
    }
}
