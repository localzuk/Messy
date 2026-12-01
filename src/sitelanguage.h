// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <utility>

class QWebEngineProfile;

/// The language Facebook's pages are shown in.
///
/// Signed out, Facebook decides from its `locale` cookie and falls back to
/// guessing from your location; Messy sets that cookie (and Accept-Language)
/// before anything loads, from the system language or the user's choice.
/// Signed in, the account's own language setting wins.
namespace SiteLanguage
{
/// World regions used to group the language menu into submenus of a
/// manageable size (4–15 entries each).
enum class Region {
    Americas,
    WesternNorthernEurope,
    SouthernEurope,
    CentralEasternEurope,
    MiddleEastAfrica,
    CaucasusCentralAsia,
    SouthAsia,
    EastSoutheastAsia,
};

struct Language {
    QString code; // Facebook locale code, e.g. "en_GB"
    QString name; // shown to the user, in that language
    Region region;
};

/// Languages Facebook offers, sorted by name.
const QList<Language> &all();

/// All regions, in menu order, with their translated names.
QList<std::pair<Region, QString>> regions();

/// Languages matching the user's preferred desktop languages (System
/// Settings → Region & Language), most preferred first.
QStringList preferred();

/// The Facebook locale closest to the system language.
QString systemDefault();

/// The configured locale, or systemDefault() when following the system.
QString effective();

/// Writes the cookie and Accept-Language header for effective().
void apply(QWebEngineProfile *profile);

/// Facebook's account language settings, for signed-in users.
QString accountSettingsUrl();
}
