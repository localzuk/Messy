// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QUrl>

namespace UrlPolicy
{
/// The page Messy opens on start and returns to with "Go > Chats".
QUrl chatsUrl();

/// True for hosts that belong to the Facebook/Meta web app and its sign-in flow.
bool isInternalHost(const QUrl &url);

/// True for paths that are part of messaging or account sign-in, as opposed
/// to the rest of Facebook (feed, profiles, groups...).
bool isMessagingPath(const QUrl &url);

/// Facebook wraps outgoing links in l.facebook.com/l.php?u=...; returns the
/// real target, or the input unchanged.
QUrl unwrapRedirect(const QUrl &url);

/// True for Facebook's home feed, which Messy replaces with the chat list.
bool isHomeFeed(const QUrl &url);
}
