// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class QMenu;
class QWebEngineView;
class QWidget;

namespace ContextMenu
{
/// Gives the engine's edit actions Breeze icons; call once per page.
void setupPageActions(QWebEngineView *view);

/// Adds the entries for what was right-clicked: spelling suggestions, link,
/// image or media, and edit actions. Returns false when nothing applied
/// (an empty spot), so callers can add navigation entries instead.
bool addPageEntries(QMenu *menu, QWebEngineView *view, QWidget *window);
}
