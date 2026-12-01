// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class QWebEngineProfile;

namespace WebProfile
{
/// The single persistent profile shared by the main window and call popups.
/// Cookies (the Facebook session), cache and granted permissions live under
/// ~/.local/share/messy/.
QWebEngineProfile *instance();

/// Re-applies settings that can change at run time (spell checking).
void applySettings();

/// Forgets granted camera, microphone and screen-sharing access (and, with
/// clipboard, clipboard access), so the next use asks again.
void forgetCapturePermissions(bool clipboard);
}
