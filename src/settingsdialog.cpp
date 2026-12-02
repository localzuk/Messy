// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "settingsdialog.h"

#include "about.h"
#include "config-messy.h"
#include "messysettings.h"

#include <KLocalizedString>
#include <KMessageWidget>
#include <KNotifyConfigWidget>

#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QPushButton>
#include <QStandardPaths>

const QString SettingsDialog::name = QStringLiteral("settings");

namespace
{
QCheckBox *addCheck(QFormLayout *form, const QString &label, const char *configKey, const QString &text)
{
    auto *box = new QCheckBox(text);
    box->setObjectName(QLatin1String("kcfg_") + QLatin1String(configKey));
    form->addRow(label, box);
    return box;
}
}

SettingsDialog::SettingsDialog(QWidget *parent)
    : KConfigDialog(parent, name, MessySettings::self())
{
    setFaceType(KPageDialog::List);
    setAttribute(Qt::WA_DeleteOnClose);

    // General
    auto *general = new QWidget(this);
    auto *gForm = new QFormLayout(general);
    m_autostart = new QCheckBox(i18nc("@option:check", "Start Messy when I log in"));
    gForm->addRow(i18nc("@label", "Startup:"), m_autostart);
    addCheck(gForm, QString(), "StartHidden", i18nc("@option:check", "Start hidden in the system tray"));
    auto *tray = addCheck(gForm, i18nc("@label", "System tray:"), "ShowTrayIcon", i18nc("@option:check", "Show icon in the system tray"));
    auto *closeToTray = addCheck(gForm, QString(), "CloseToTray", i18nc("@option:check", "Keep running in the tray when the window is closed"));
    addCheck(gForm, i18nc("@label", "Task Manager:"), "ShowLauncherBadge", i18nc("@option:check", "Show unread count on the task entry"));
    connect(tray, &QCheckBox::toggled, closeToTray, &QWidget::setEnabled);
    connect(m_autostart, &QCheckBox::toggled, this, &SettingsDialog::updateButtons);
    addPage(general, i18nc("@title:tab", "General"), QStringLiteral("preferences-system-windows"));

    // Notifications
    auto *notifications = new QWidget(this);
    auto *nForm = new QFormLayout(notifications);
    auto *enabled = addCheck(nForm, i18nc("@label", "New messages:"), "NotificationsEnabled", i18nc("@option:check", "Show a notification"));
    auto *preview = addCheck(nForm, QString(), "ShowMessagePreview", i18nc("@option:check", "Include sender and message text"));
    auto *inlineReply = addCheck(nForm, QString(), "InlineReply", i18nc("@option:check", "Allow replying from the notification"));
    auto *replyNote = new KMessageWidget(i18nc("@info",
                                               "Replying from a notification works by opening the conversation in the background and typing into it. "
                                               "If Messy can't confirm the right conversation opened, it won't send. It brings the window forward "
                                               "with your text in the message box instead."));
    replyNote->setMessageType(KMessageWidget::Information);
    replyNote->setWordWrap(true);
    replyNote->setCloseButtonVisible(false);
    nForm->addRow(replyNote);
    auto *configureNotifications = new QPushButton(QIcon::fromTheme(QStringLiteral("preferences-desktop-notification-bell")),
                                                   i18nc("@action:button", "Configure Notifications…"));
    nForm->addRow(QString(), configureNotifications);
    connect(configureNotifications, &QPushButton::clicked, this, [this] {
        KNotifyConfigWidget::configure(this);
    });
    auto syncEnabled = [=](bool on) {
        preview->setEnabled(on);
        inlineReply->setEnabled(on);
    };
    connect(enabled, &QCheckBox::toggled, this, syncEnabled);
    addPage(notifications, i18nc("@title:tab", "Notifications"), QStringLiteral("preferences-desktop-notification-bell"));

    // Performance & web
    auto *web = new QWidget(this);
    auto *wForm = new QFormLayout(web);
    addCheck(wForm, i18nc("@label", "Typing:"), "SpellCheck", i18nc("@option:check", "Check spelling"));
    addCheck(wForm, i18nc("@label", "Memory:"), "LowMemoryMode", i18nc("@option:check", "Use fewer background processes (applies after restart)"));
    addPage(web, i18nc("@title:tab", "Advanced"), QStringLiteral("preferences-other"));

    // About: version, copyright, license, authors and libraries
    addPage(About::createPage(this), i18nc("@title:tab", "About Messy"), QStringLiteral("help-about"));

    updateWidgets();
    closeToTray->setEnabled(MessySettings::showTrayIcon());
    syncEnabled(MessySettings::notificationsEnabled());
}

QString SettingsDialog::autostartPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/autostart/" MESSY_APP_ID ".desktop");
}

bool SettingsDialog::autostartEnabled()
{
    return QFile::exists(autostartPath());
}

namespace
{
// "Start hidden" is a setting of its own, so the login entry starts Messy
// plainly and lets that setting decide.
const QByteArray autostartEntry = "[Desktop Entry]\n"
                                  "Type=Application\n"
                                  "Name=Messy\n"
                                  "Exec=messy\n"
                                  "Icon=" MESSY_APP_ID "\n"
                                  "X-GNOME-Autostart-enabled=true\n"
                                  "NoDisplay=true\n";

void writeAutostart()
{
    QDir().mkpath(QFileInfo(SettingsDialog::autostartPath()).absolutePath());
    QFile f(SettingsDialog::autostartPath());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(autostartEntry);
    }
}
}

void SettingsDialog::updateAutostartEntry()
{
    // Entries written by Messy 0.1.0 always passed --hidden.
    QFile f(autostartPath());
    if (f.open(QIODevice::ReadOnly) && f.readAll() != autostartEntry) {
        f.close();
        writeAutostart();
    }
}

void SettingsDialog::updateSettings()
{
    KConfigDialog::updateSettings();
    if (m_autostart->isChecked() == autostartEnabled()) {
        return;
    }
    if (m_autostart->isChecked()) {
        writeAutostart();
    } else {
        QFile::remove(autostartPath());
    }
}

void SettingsDialog::updateWidgets()
{
    KConfigDialog::updateWidgets();
    m_autostart->setChecked(autostartEnabled());
}

void SettingsDialog::updateWidgetsDefault()
{
    KConfigDialog::updateWidgetsDefault();
    m_autostart->setChecked(false);
}

bool SettingsDialog::hasChanged()
{
    return KConfigDialog::hasChanged() || m_autostart->isChecked() != autostartEnabled();
}

bool SettingsDialog::isDefault()
{
    return KConfigDialog::isDefault() && !m_autostart->isChecked();
}
