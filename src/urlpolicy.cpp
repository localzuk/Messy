// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "urlpolicy.h"

#include <QStringList>
#include <QUrlQuery>

namespace
{
bool hostMatches(const QString &host, const QString &domain)
{
    return host == domain || host.endsWith(QLatin1Char('.') + domain);
}
}

QUrl UrlPolicy::chatsUrl()
{
    return QUrl(QStringLiteral("https://www.facebook.com/messages/"));
}

bool UrlPolicy::isInternalHost(const QUrl &url)
{
    if (url.scheme() != QLatin1String("https") && url.scheme() != QLatin1String("http")) {
        return false;
    }
    const QString host = url.host().toLower();
    static const QStringList domains = {
        QStringLiteral("facebook.com"),
        QStringLiteral("messenger.com"),
        QStringLiteral("meta.com"), // Accounts Center and sign-in
    };
    for (const QString &d : domains) {
        if (hostMatches(host, d)) {
            return true;
        }
    }
    return false;
}

bool UrlPolicy::isMessagingPath(const QUrl &url)
{
    if (!isInternalHost(url)) {
        return false;
    }
    // Everything outside www./web./m. facebook.com (Accounts Center, meta.com
    // sign-in, messenger.com redirects) is part of signing in or messaging.
    const QString host = url.host().toLower();
    if (host != QLatin1String("www.facebook.com") && host != QLatin1String("facebook.com") && host != QLatin1String("web.facebook.com")
        && host != QLatin1String("m.facebook.com")) {
        return true;
    }

    const QString path = url.path();
    if (path.isEmpty() || path == QLatin1String("/")) {
        return true;
    }
    static const QStringList prefixes = {
        QStringLiteral("/messages"),
        QStringLiteral("/groupcall"),
        QStringLiteral("/videocall"),
        QStringLiteral("/call"),
        QStringLiteral("/login"),
        QStringLiteral("/logout"),
        QStringLiteral("/checkpoint"),
        QStringLiteral("/two_step_verification"),
        QStringLiteral("/two_factor"),
        QStringLiteral("/auth"),
        QStringLiteral("/recover"),
        QStringLiteral("/dialog"),
        QStringLiteral("/privacy/consent"),
        QStringLiteral("/cookie"),
        QStringLiteral("/settings"),
        QStringLiteral("/security"),
        QStringLiteral("/device-based"),
        QStringLiteral("/confirmemail"),
    };
    for (const QString &p : prefixes) {
        if (path.startsWith(p)) {
            return true;
        }
    }
    return false;
}

QUrl UrlPolicy::unwrapRedirect(const QUrl &url)
{
    const QString host = url.host().toLower();
    if ((host == QLatin1String("l.facebook.com") || host == QLatin1String("lm.facebook.com") || host == QLatin1String("l.messenger.com"))
        && url.path() == QLatin1String("/l.php")) {
        const QUrl target(QUrlQuery(url).queryItemValue(QStringLiteral("u"), QUrl::FullyDecoded));
        if (target.isValid() && (target.scheme() == QLatin1String("https") || target.scheme() == QLatin1String("http"))) {
            return target;
        }
    }
    return url;
}

bool UrlPolicy::isHomeFeed(const QUrl &url)
{
    const QString host = url.host().toLower();
    const bool fbHost = host == QLatin1String("www.facebook.com") || host == QLatin1String("facebook.com") || host == QLatin1String("web.facebook.com");
    return fbHost && (url.path().isEmpty() || url.path() == QLatin1String("/")) && !url.hasQuery();
}
