// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QIcon>
#include <QString>

/// Tray icons drawn at run time, in the style of Breeze's 22 px monochrome
/// status icons: 1 px outlines in the colour scheme's text colour, accents
/// in the highlight colour.
namespace TrayArt
{
/// The given icon with an unread count badge (accent circle, "9+" above 9)
/// in its top-right corner, cut out of the artwork beneath it.
QIcon withBadge(const QIcon &base, int count);

/// A pinned conversation: a speech bubble outline holding the chat's
/// initial, with the accent-coloured unread dot when it has unread messages.
QIcon monogram(const QString &name, bool unread);
}
