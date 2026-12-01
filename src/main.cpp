// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "config-messy.h"
#include "mainwindow.h"
#include "messy-version.h"
#include "messysettings.h"
#include "settingsdialog.h"

#include <KAboutData>
#include <KCrash>
#include <KDBusService>
#include <KLocalizedString>
#include <KWindowSystem>

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    KLocalizedString::setApplicationDomain("messy");

    KAboutData about(QStringLiteral("messy"),
                     i18n("Messy"),
                     QStringLiteral(MESSY_VERSION_STRING),
                     i18n("A Plasma desktop client for Messenger on Facebook"),
                     KAboutLicense::GPL_V3,
                     i18n("© 2026 Tony Ayre"));
    about.setLicense(KAboutLicense::GPL_V3, KAboutLicense::OrLaterVersions);
    about.addAuthor(QStringLiteral("Tony Ayre"), i18n("Author"), QStringLiteral("me@tonyayre.net"));
    // Messy isn't a KDE project, so bugs don't go to bugs.kde.org.
    about.setBugAddress(QByteArrayLiteral("me@tonyayre.net"));
    about.setShortDescription(i18n("Chat with your Messenger contacts from the Plasma desktop"));
    about.setOtherText(i18n("Messy is not affiliated with or endorsed by Meta Platforms, Inc. "
                            "It shows the Messenger section of facebook.com and integrates it with Plasma."));
    about.setDesktopFileName(QStringLiteral(MESSY_APP_ID));
    // Keeps the D-Bus name out of the org.kde namespace: io.github.messy.messy
    about.setOrganizationDomain(QByteArrayLiteral("messy.github.io"));
    KAboutData::setApplicationData(about);
    QApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral(MESSY_APP_ID)));

    KCrash::initialize();

    QCommandLineParser parser;
    parser.addOption(QCommandLineOption(QStringLiteral("hidden"), i18n("Start hidden in the system tray")));
    about.setupCommandLine(&parser);
    parser.process(app);
    about.processCommandLine(&parser);

    // A second launch brings the running instance forward instead.
    KDBusService service(KDBusService::Unique);
    SettingsDialog::updateAutostartEntry();

    // Chromium reads its flags when the first web profile is created, which
    // happens below in MainWindow. User-supplied flags are kept.
    if (MessySettings::lowMemoryMode()) {
        QByteArray flags = qgetenv("QTWEBENGINE_CHROMIUM_FLAGS");
        // Fewer renderer processes, and no idle spare renderer kept warm.
        // Site isolation stays on: it is a security boundary.
        flags += " --renderer-process-limit=1 --process-per-site"
                 " --disable-features=SpareRendererForSitePerProcess,BackForwardCache";
        qputenv("QTWEBENGINE_CHROMIUM_FLAGS", flags.trimmed());
    }

    auto *window = new MainWindow;
    QObject::connect(&service, &KDBusService::activateRequested, window, [window] {
        KWindowSystem::updateStartupId(window->windowHandle());
        window->activate();
    });

    const bool startHidden = (parser.isSet(QStringLiteral("hidden")) || MessySettings::startHidden()) && window->trayAvailable();
    if (!startHidden) {
        window->show();
    }

    return app.exec();
}
