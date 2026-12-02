// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class KAboutData;
class QWidget;

namespace About
{
/// Messy's name, version, copyright, license, authors and the libraries it
/// is built on. Used by Help ▸ About Messy and the About page in Settings.
KAboutData data();

/// The contents of the standard KDE About dialog, for embedding in a page of
/// another dialog (Settings): the About, Components, Authors and Thanks tabs,
/// with the same links to the homepage, licenses and authors' addresses.
QWidget *createPage(QWidget *parent);
}
