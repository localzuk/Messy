// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class PageBridge;
class QWebEngineView;
class QWidget;

namespace Diagnostics
{
/// Writes a structure-only report about a window and its page (sizes, roles,
/// visibility, Messy's state; no message text, names or ids) to
/// ~/.local/share/messy/diagnostics.txt and tells the user where it is.
void save(QWidget *window, QWebEngineView *view, PageBridge *bridge);
}
