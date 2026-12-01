// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "sitelanguage.h"

#include "messysettings.h"

#include <KLocalizedString>

#include <QCollator>
#include <QDateTime>
#include <QLocale>
#include <QNetworkCookie>
#include <QWebEngineCookieStore>
#include <QWebEngineProfile>

#include <algorithm>

namespace
{
// Locale codes Facebook accepts, by region. es_LA and ar_AR are Facebook's
// own codes for Latin American Spanish and Arabic.
using R = SiteLanguage::Region;
const std::pair<const char *, R> codes[] = {
    {"en_US", R::Americas}, {"es_LA", R::Americas}, {"fr_CA", R::Americas}, {"pt_BR", R::Americas},

    {"cy_GB", R::WesternNorthernEurope}, {"da_DK", R::WesternNorthernEurope}, {"de_DE", R::WesternNorthernEurope},
    {"en_GB", R::WesternNorthernEurope}, {"et_EE", R::WesternNorthernEurope}, {"fi_FI", R::WesternNorthernEurope},
    {"fr_FR", R::WesternNorthernEurope}, {"ga_IE", R::WesternNorthernEurope}, {"is_IS", R::WesternNorthernEurope},
    {"lt_LT", R::WesternNorthernEurope}, {"lv_LV", R::WesternNorthernEurope}, {"nb_NO", R::WesternNorthernEurope},
    {"nl_NL", R::WesternNorthernEurope}, {"nn_NO", R::WesternNorthernEurope}, {"sv_SE", R::WesternNorthernEurope},

    {"ca_ES", R::SouthernEurope}, {"el_GR", R::SouthernEurope}, {"es_ES", R::SouthernEurope}, {"eu_ES", R::SouthernEurope},
    {"gl_ES", R::SouthernEurope}, {"it_IT", R::SouthernEurope}, {"pt_PT", R::SouthernEurope}, {"sq_AL", R::SouthernEurope},

    {"be_BY", R::CentralEasternEurope}, {"bg_BG", R::CentralEasternEurope}, {"bs_BA", R::CentralEasternEurope},
    {"cs_CZ", R::CentralEasternEurope}, {"hr_HR", R::CentralEasternEurope}, {"hu_HU", R::CentralEasternEurope},
    {"mk_MK", R::CentralEasternEurope}, {"pl_PL", R::CentralEasternEurope}, {"ro_RO", R::CentralEasternEurope},
    {"ru_RU", R::CentralEasternEurope}, {"sk_SK", R::CentralEasternEurope}, {"sl_SI", R::CentralEasternEurope},
    {"sr_RS", R::CentralEasternEurope}, {"uk_UA", R::CentralEasternEurope},

    {"af_ZA", R::MiddleEastAfrica}, {"ar_AR", R::MiddleEastAfrica}, {"fa_IR", R::MiddleEastAfrica},
    {"he_IL", R::MiddleEastAfrica}, {"sw_KE", R::MiddleEastAfrica}, {"tr_TR", R::MiddleEastAfrica},

    {"az_AZ", R::CaucasusCentralAsia}, {"hy_AM", R::CaucasusCentralAsia}, {"ka_GE", R::CaucasusCentralAsia},
    {"kk_KZ", R::CaucasusCentralAsia}, {"mn_MN", R::CaucasusCentralAsia},

    {"bn_IN", R::SouthAsia}, {"gu_IN", R::SouthAsia}, {"hi_IN", R::SouthAsia}, {"kn_IN", R::SouthAsia},
    {"ml_IN", R::SouthAsia}, {"mr_IN", R::SouthAsia}, {"ne_NP", R::SouthAsia}, {"pa_IN", R::SouthAsia},
    {"si_LK", R::SouthAsia}, {"ta_IN", R::SouthAsia}, {"te_IN", R::SouthAsia}, {"ur_PK", R::SouthAsia},

    {"id_ID", R::EastSoutheastAsia}, {"ja_JP", R::EastSoutheastAsia}, {"km_KH", R::EastSoutheastAsia},
    {"ko_KR", R::EastSoutheastAsia}, {"ms_MY", R::EastSoutheastAsia}, {"th_TH", R::EastSoutheastAsia},
    {"tl_PH", R::EastSoutheastAsia}, {"vi_VN", R::EastSoutheastAsia}, {"zh_CN", R::EastSoutheastAsia},
    {"zh_HK", R::EastSoutheastAsia}, {"zh_TW", R::EastSoutheastAsia},
};

// The Qt locale used to name a Facebook locale.
QLocale qtLocaleFor(const QString &code)
{
    if (code == QLatin1String("es_LA")) {
        return QLocale(QStringLiteral("es_419"));
    }
    if (code == QLatin1String("ar_AR")) {
        return QLocale(QStringLiteral("ar"));
    }
    if (code == QLatin1String("tl_PH")) {
        return QLocale(QStringLiteral("fil_PH"));
    }
    return QLocale(code);
}

QString capitalised(QString s)
{
    if (!s.isEmpty()) {
        s[0] = s[0].toUpper();
    }
    return s;
}
}

const QList<SiteLanguage::Language> &SiteLanguage::all()
{
    static const QList<Language> list = [] {
        // Languages offered in more than one variant get the region added.
        QHash<QString, int> perLanguage;
        for (const auto &[c, region] : codes) {
            perLanguage[QString::fromLatin1(c).left(2)]++;
        }
        QList<Language> result;
        for (const auto &[c, region] : codes) {
            const QString code = QString::fromLatin1(c);
            const QLocale l = qtLocaleFor(code);
            QString name = capitalised(l.nativeLanguageName());
            if (name.isEmpty()) {
                name = code;
            } else if (perLanguage.value(code.left(2)) > 1) {
                const QString region = code == QLatin1String("es_LA") ? QStringLiteral("Latinoamérica") : l.nativeTerritoryName();
                name += QStringLiteral(" (%1)").arg(region);
            }
            result.append({code, name, region});
        }
        QCollator collator;
        collator.setCaseSensitivity(Qt::CaseInsensitive);
        std::sort(result.begin(), result.end(), [&collator](const Language &a, const Language &b) {
            return collator.compare(a.name, b.name) < 0;
        });
        return result;
    }();
    return list;
}

QString SiteLanguage::systemDefault()
{
    // Walk the user's preferred languages (System Settings → Region & Language)
    // and take the first Facebook offers: exact match, then same language.
    for (QString ui : QLocale().uiLanguages()) {
        ui.replace(QLatin1Char('-'), QLatin1Char('_'));
        const QLocale wanted(ui);
        const QString lang = ui.section(QLatin1Char('_'), 0, 0);

        for (const auto &[c, region] : codes) {
            if (ui == QLatin1String(c)) {
                return ui;
            }
        }
        // Language matches: prefer Facebook's regional variant for the
        // user's region (es_MX → es_LA, en_US vs en_GB, pt_BR vs pt_PT).
        QString fallback;
        for (const auto &[c, region] : codes) {
            const QString code = QString::fromLatin1(c);
            if (code.section(QLatin1Char('_'), 0, 0) != lang) {
                continue;
            }
            if (code == QLatin1String("es_LA") && wanted.territory() != QLocale::Spain && wanted.territory() != QLocale::AnyTerritory) {
                return code;
            }
            if (code == QLatin1String("en_US")
                && (wanted.territory() == QLocale::UnitedStates || wanted.territory() == QLocale::Canada || wanted.territory() == QLocale::Philippines)) {
                return code;
            }
            if (fallback.isEmpty()) {
                fallback = code;
            }
        }
        if (!fallback.isEmpty()) {
            return fallback;
        }
    }
    return QStringLiteral("en_GB");
}

QList<std::pair<SiteLanguage::Region, QString>> SiteLanguage::regions()
{
    return {
        {Region::Americas, i18nc("@title:menu world region", "Americas")},
        {Region::WesternNorthernEurope, i18nc("@title:menu world region", "Western and Northern Europe")},
        {Region::SouthernEurope, i18nc("@title:menu world region", "Southern Europe")},
        {Region::CentralEasternEurope, i18nc("@title:menu world region", "Central and Eastern Europe")},
        {Region::MiddleEastAfrica, i18nc("@title:menu world region", "Middle East and Africa")},
        {Region::CaucasusCentralAsia, i18nc("@title:menu world region", "Caucasus and Central Asia")},
        {Region::SouthAsia, i18nc("@title:menu world region", "South Asia")},
        {Region::EastSoutheastAsia, i18nc("@title:menu world region", "East and Southeast Asia")},
    };
}

QStringList SiteLanguage::preferred()
{
    QStringList result;
    for (QString ui : QLocale().uiLanguages()) {
        ui.replace(QLatin1Char('-'), QLatin1Char('_'));
        const QString lang = ui.section(QLatin1Char('_'), 0, 0);
        // Exact locale first, then every variant of the same language.
        for (const auto &[c, region] : codes) {
            const QString code = QString::fromLatin1(c);
            if (code == ui && !result.contains(code)) {
                result << code;
            }
        }
        for (const auto &[c, region] : codes) {
            const QString code = QString::fromLatin1(c);
            if (code.section(QLatin1Char('_'), 0, 0) == lang && !result.contains(code)) {
                result << code;
            }
        }
    }
    return result;
}

QString SiteLanguage::effective()
{
    const QString chosen = MessySettings::siteLanguage();
    if (!chosen.isEmpty()) {
        for (const Language &l : all()) {
            if (l.code == chosen) {
                return chosen;
            }
        }
    }
    return systemDefault();
}

void SiteLanguage::apply(QWebEngineProfile *profile)
{
    const QString code = effective();

    QNetworkCookie cookie(QByteArrayLiteral("locale"), code.toUtf8());
    cookie.setDomain(QStringLiteral(".facebook.com"));
    cookie.setPath(QStringLiteral("/"));
    cookie.setSecure(true);
    cookie.setExpirationDate(QDateTime::currentDateTimeUtc().addYears(1));
    profile->cookieStore()->setCookie(cookie, QUrl(QStringLiteral("https://www.facebook.com/")));

    // Also ask for it in Accept-Language, with English as a last resort.
    const QString bcp47 = QString(code).replace(QLatin1Char('_'), QLatin1Char('-'));
    const QString lang = code.section(QLatin1Char('_'), 0, 0);
    QStringList accept{bcp47};
    if (lang != bcp47) {
        accept << lang + QStringLiteral(";q=0.9");
    }
    if (lang != QLatin1String("en")) {
        accept << QStringLiteral("en;q=0.5");
    }
    profile->setHttpAcceptLanguage(accept.join(QLatin1Char(',')));
}

QString SiteLanguage::accountSettingsUrl()
{
    return QStringLiteral("https://www.facebook.com/settings/?tab=language");
}
