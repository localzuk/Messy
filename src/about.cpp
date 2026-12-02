// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "about.h"

#include "config-messy.h"
#include "messy-version.h"

#include <KAboutApplicationDialog>
#include <KAboutData>
#include <KLocalizedString>
#include <kcoreaddons_version.h>

#include <QDialogButtonBox>
#include <QIcon>
#include <QVBoxLayout>
#include <QtWebEngineCore/qtwebenginecoreglobal.h>

namespace About
{
KAboutData data()
{
    KAboutData about(QStringLiteral("messy"),
                     i18n("Messy"),
                     QStringLiteral(MESSY_VERSION_STRING),
                     i18n("A Plasma desktop client for Messenger on Facebook"),
                     KAboutLicense::GPL_V3,
                     i18n("© 2026 Tony Ayre"));
    about.setLicense(KAboutLicense::GPL_V3, KAboutLicense::OrLaterVersions);
    about.addAuthor(QStringLiteral("Tony Ayre"), i18n("Author and maintainer"), QStringLiteral("me@tonyayre.net"), QStringLiteral("https://github.com/localzuk"));
    about.setTranslator(i18nc("NAME OF TRANSLATORS", "Your names"), i18nc("EMAIL OF TRANSLATORS", "Your emails"));
    about.setHomepage(QStringLiteral("https://github.com/localzuk/Messy"));
    // Messy isn't a KDE project, so bugs don't go to bugs.kde.org.
    about.setBugAddress(QByteArrayLiteral("me@tonyayre.net"));
    about.setShortDescription(i18n("Chat with your Messenger contacts from the Plasma desktop"));
    about.setOtherText(i18n("Messy is an independent project, not affiliated with or endorsed by Meta Platforms, Inc. "
                            "It shows the Messenger section of facebook.com and integrates it with Plasma.\n\n"
                            "Facebook and Messenger are trademarks of Meta Platforms, Inc."));
    about.setDesktopFileName(QStringLiteral(MESSY_APP_ID));
    about.setProgramLogo(QIcon::fromTheme(QStringLiteral(MESSY_APP_ID)));
    // Keeps the D-Bus name out of the org.kde namespace: io.github.messy.messy
    about.setOrganizationDomain(QByteArrayLiteral("messy.github.io"));

    // KDE Frameworks, Qt and the windowing system are listed by the About
    // dialog itself; these are the other libraries Messy is built on.
    about.addComponent(i18n("Qt WebEngine"),
                       i18n("Web engine that shows Messenger"),
                       QString::fromLatin1(qWebEngineVersion()),
                       QStringLiteral("https://doc.qt.io/qt-6/qtwebengine-index.html"),
                       KAboutLicense::LGPL_V3);
    about.addComponent(i18n("Chromium"),
                       i18n("Browser engine inside Qt WebEngine"),
                       QString::fromLatin1(qWebEngineChromiumVersion()),
                       QStringLiteral("https://www.chromium.org/"),
#if KCOREADDONS_VERSION >= QT_VERSION_CHECK(6, 9, 0)
                       KAboutLicense::BSD_3_Clause
#else
                       KAboutLicense::Unknown
#endif
    );
    about.addComponent(i18n("Layer Shell Qt"),
                       i18n("Docks chats to the edge of the screen on Wayland"),
                       QStringLiteral(LAYERSHELLQT_VERSION_STRING),
                       QStringLiteral("https://invent.kde.org/plasma/layer-shell-qt"),
                       KAboutLicense::LGPL_V3);
    return about;
}

QWidget *createPage(QWidget *parent)
{
    auto *page = new QWidget(parent);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);

    // The standard dialog, shown as a plain widget inside the page. Its own
    // Close button would close only itself, so it's hidden: the Settings
    // window has its own.
    auto *dialog = new KAboutApplicationDialog(KAboutData::applicationData(), page);
    dialog->setWindowFlags(Qt::Widget);
    if (auto *buttons = dialog->findChild<QDialogButtonBox *>()) {
        buttons->hide();
    }
    layout->addWidget(dialog);
    return page;
}
}
