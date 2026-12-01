// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "trayicon.h"

#include "config-messy.h"
#include "messysettings.h"
#include "trayart.h"

#include <KLocalizedString>
#include <KStatusNotifierItem>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QStandardPaths>
#include <QMenu>
#include <QWidget>

TrayIcon::TrayIcon(QWidget *window, QObject *parent)
    : QObject(parent)
    , m_window(window)
{
}

void TrayIcon::setVisible(bool visible)
{
    if (visible == isVisible()) {
        return;
    }
    if (!visible) {
        delete m_item;
        m_item = nullptr;
        return;
    }

    m_item = new KStatusNotifierItem(QStringLiteral(MESSY_APP_ID), this);
    m_item->setCategory(KStatusNotifierItem::Communications);
    m_item->setStatus(KStatusNotifierItem::Active);
    m_item->setTitle(i18n("Messy"));
    m_window->winId(); // make sure the native window exists, even when starting hidden
    m_item->setAssociatedWindow(m_window->windowHandle());
    m_item->setStandardActionsEnabled(true);
    connect(m_item, &KStatusNotifierItem::quitRequested, this, &TrayIcon::quitRequested);
    setUnreadCount(m_unread);
}

bool TrayIcon::isVisible() const
{
    return m_item != nullptr;
}

void TrayIcon::addMenuAction(QAction *action)
{
    if (m_item) {
        // Above the standard Restore/Quit entries, which the tray adds the
        // first time the menu opens. Inserting an action that is already
        // there would move it to the end, below Quit.
        QMenu *menu = m_item->contextMenu();
        if (menu->actions().contains(action)) {
            return;
        }
        menu->insertAction(menu->actions().value(0), action);
    }
}

namespace
{
// Plasma's panel resolves tray icons by name in its own icon search path,
// which only covers the standard data folders. When Messy runs from a custom
// prefix (a build tree, /opt...) the name would draw as a blank space, so
// hand over the rendered icon instead.
bool panelCanResolve(const QString &name, const QString &context)
{
    QStringList roots{QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation),
                      QStringLiteral("/usr/share"),
                      QStringLiteral("/usr/local/share"),
                      QStringLiteral("/var/lib/flatpak/exports/share"),
                      QDir::homePath() + QStringLiteral("/.local/share/flatpak/exports/share")};
    for (const QString &root : roots) {
        if (QFileInfo::exists(root + QStringLiteral("/icons/hicolor/scalable/") + context + QLatin1Char('/') + name + QStringLiteral(".svg"))) {
            return true;
        }
    }
    return false;
}

void setTrayIcon(KStatusNotifierItem *item, const QString &name, bool attention)
{
    if (panelCanResolve(name, QStringLiteral("status"))) {
        attention ? item->setAttentionIconByName(name) : item->setIconByName(name);
    } else {
        // KIconLoader colours the symbolic SVG for the current colour scheme.
        const QIcon icon = QIcon::fromTheme(name);
        attention ? item->setAttentionIconByPixmap(icon) : item->setIconByPixmap(icon);
    }
}

void setTrayToolTip(KStatusNotifierItem *item, const QString &title, const QString &subtitle)
{
    const QString appIcon = QStringLiteral(MESSY_APP_ID);
    if (panelCanResolve(appIcon, QStringLiteral("apps"))) {
        item->setToolTip(appIcon, title, subtitle);
    } else {
        item->setToolTip(QIcon::fromTheme(appIcon), title, subtitle);
    }
}
}

void TrayIcon::setUnreadCount(int count)
{
    m_unread = count;
    if (m_item) {
        if (count > 0) {
            // The tray protocol has no badges, so the count is drawn into the icon.
            const QIcon badged = TrayArt::withBadge(QIcon::fromTheme(QStringLiteral(MESSY_APP_ID "-symbolic")), count);
            m_item->setIconByPixmap(badged);
            m_item->setAttentionIconByPixmap(badged);
            m_item->setStatus(KStatusNotifierItem::NeedsAttention);
            setTrayToolTip(m_item, i18n("Messy"), i18np("1 unread chat", "%1 unread chats", count));
        } else {
            setTrayIcon(m_item, QStringLiteral(MESSY_APP_ID "-symbolic"), false);
            m_item->setStatus(KStatusNotifierItem::Active);
            setTrayToolTip(m_item, i18n("Messy"), i18n("No unread chats"));
        }
    }
    updateBadge();
}

// The Unity LauncherEntry protocol is what Plasma's task manager listens to
// for count badges.
void TrayIcon::updateBadge()
{
    const bool show = MessySettings::showLauncherBadge() && m_unread > 0;
    QDBusMessage signal = QDBusMessage::createSignal(QStringLiteral("/io/github/messy/UnityLauncher"),
                                                     QStringLiteral("com.canonical.Unity.LauncherEntry"),
                                                     QStringLiteral("Update"));
    signal << QStringLiteral("application://" MESSY_APP_ID ".desktop")
           << QVariantMap{
                  {QStringLiteral("count"), qint64(m_unread)},
                  {QStringLiteral("count-visible"), show},
              };
    QDBusConnection::sessionBus().send(signal);
}
