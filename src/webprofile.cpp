// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "webprofile.h"

#include "messysettings.h"
#include "sitelanguage.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QWebEnginePermission>
#include <QWebEngineProfile>

namespace
{
void forgetPermissions(QWebEngineProfile *profile, bool clipboard)
{
    using Type = QWebEnginePermission::PermissionType;
    for (const QWebEnginePermission &permission : profile->listAllPermissions()) {
        switch (permission.permissionType()) {
        case Type::MediaAudioCapture:
        case Type::MediaVideoCapture:
        case Type::MediaAudioVideoCapture:
        case Type::DesktopVideoCapture:
        case Type::DesktopAudioVideoCapture:
            permission.reset();
            break;
        case Type::ClipboardReadWrite:
            if (clipboard) {
                permission.reset();
            }
            break;
        default:
            break;
        }
    }
}
}

QWebEngineProfile *WebProfile::instance()
{
    static QWebEngineProfile *profile = [] {
        auto *p = new QWebEngineProfile(QStringLiteral("default"), qApp);
        const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        p->setPersistentStoragePath(dataDir + QStringLiteral("/webengine"));
        p->setCachePath(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/webengine"));
        p->setPersistentCookiesPolicy(QWebEngineProfile::AllowPersistentCookies);
        p->setHttpCacheType(QWebEngineProfile::DiskHttpCache);
        p->setHttpCacheMaximumSize(96 * 1024 * 1024);
        p->setPersistentPermissionsPolicy(QWebEngineProfile::PersistentPermissionsPolicy::StoreOnDisk);

        // Facebook serves a reduced "unsupported browser" page to unknown engines.
        // Present the plain Chromium user agent that QtWebEngine is built on.
        QString ua = p->httpUserAgent();
        ua.remove(QRegularExpression(QStringLiteral("QtWebEngine/[^ ]+ ")));
        p->setHttpUserAgent(ua);

        // Notification access is kept on disk; anything that can watch,
        // listen or read the clipboard is granted for one session at most.
        forgetPermissions(p, true);
        return p;
    }();
    return profile;
}

void WebProfile::forgetCapturePermissions(bool clipboard)
{
    forgetPermissions(instance(), clipboard);
}

void WebProfile::applySettings()
{
    QWebEngineProfile *p = instance();
    SiteLanguage::apply(p);

    const bool spell = MessySettings::spellCheck();
    p->setSpellCheckEnabled(spell);
    if (spell) {
        // Use only dictionaries that are actually installed; distributions name
        // them either en_GB.bdic or en-GB.bdic.
        QString dictDir = qEnvironmentVariable("QTWEBENGINE_DICTIONARIES_PATH");
        if (dictDir.isEmpty()) {
            dictDir = QLibraryInfo::path(QLibraryInfo::DataPath) + QStringLiteral("/qtwebengine_dictionaries");
        }
        QStringList langs;
        for (const QString &ui : QLocale().uiLanguages()) {
            for (QString name : {ui, QString(ui).replace(QLatin1Char('-'), QLatin1Char('_')), QString(ui).replace(QLatin1Char('_'), QLatin1Char('-'))}) {
                if (!langs.contains(name) && QFileInfo::exists(dictDir + QLatin1Char('/') + name + QStringLiteral(".bdic"))) {
                    langs << name;
                    break;
                }
            }
        }
        p->setSpellCheckLanguages(langs);
        p->setSpellCheckEnabled(!langs.isEmpty());
    }
}
