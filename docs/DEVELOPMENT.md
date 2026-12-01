<!--
    SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
    SPDX-License-Identifier: GPL-3.0-or-later
-->

# Developing Messy

This page covers how Messy is built and how it works inside. For using
Messy, see the [README](../README.md).

## Building

You need:
- Qt 6.8 or later: Widgets, DBus and WebEngine.
- KDE Frameworks 6.5 or later: CoreAddons, Config, ConfigWidgets, Crash, DBusAddons, GlobalAccel, I18n, KIO, Notifications, NotifyConfig, StatusNotifierItem, WindowSystem and XmlGui.
- LayerShellQt from Plasma (`layer-shell-qt`), for the chat dock.
- Extra CMake Modules.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$HOME/.local
```

```bash
cmake --build build -j
```

```bash
cmake --install build
```

Installing matters, because the icons, notification events (`messy.notifyrc`) and desktop file are looked up from the install location. To try a build without installing, install it to a staging folder and add that folder to `XDG_DATA_DIRS`:

```bash
cmake --install build --prefix build/stage && XDG_DATA_DIRS=$PWD/build/stage/share:/usr/share build/stage/bin/messy
```

### Arch Linux package

`packaging/arch/PKGBUILD` builds a `messy-git` package from the repository's latest commit; uncommitted changes aren't included. The version comes from the git history. Run this from `packaging/arch`:

```bash
makepkg -fi
```

### Continuous integration

GitHub Actions builds every push to `main` and every pull request in an Arch Linux container (`.github/workflows/build.yml`). Arch is used because Ubuntu LTS ships Qt and KDE Frameworks versions that are too old. The workflow also validates the desktop file and the AppStream metadata, and checks that the binary starts.

### Application id

The application id is `io.github.messy.Messy`, and the D-Bus name is `io.github.messy.messy`. To publish under your own domain, pass `-DMESSY_APP_ID=…` and rename the icon files and the ids in `src/messy.notifyrc` to match.

## Source layout

```
src/main.cpp            app setup, command line (--hidden), Chromium flags
src/mainwindow.*        KXmlGuiWindow: actions, context menu, tray and close behaviour
src/webpage.*           navigation policy, popups, permission prompts
src/urlpolicy.*         which URLs stay in-app vs. open in the browser
src/webprofile.*        persistent profile, user agent, spell-check dictionaries
src/notifier.*          web notifications → KNotification, inline reply
src/trayicon.*          KStatusNotifierItem + task manager badge
src/downloads.*         downloads as KJobs in Plasma's progress tracker
src/popupwindow.*       call windows
src/chatwindow.*        per-conversation windows, their toolbar, discard timer, dock management
src/chatdock.*          the screen-edge dock (layer-shell / X11 strut)
src/pinnedchats.*       pinned chats and their tray entries
src/trayart.*           run-time tray artwork (badge, monograms)
src/pagebridge.*        talks to messy.js: panels, details, unread, switching chats
src/messy.js            in-page script (isolated world): layout, unread detection
src/contextmenu.*       right-click menu shared by all windows
src/diagnostics.*       structure-only diagnostics report
src/sitelanguage.*      Facebook language choice and regions
src/settingsdialog.*    KConfigDialog pages
src/messy.kcfg          settings schema (KConfigXT)
```

## Plasma integration

| Feature | How |
|---|---|
| Notifications | Web notifications become `KNotification`s (event `newMessage`). Notifications that share a tag replace each other, and duplicates from several open pages are merged within 5 seconds. Any page (main or chat window) may be the one Facebook sends them from, so clicking one brings forward whichever window the click moved, passing the XDG activation token. |
| Inline reply | `KNotificationReplyAction`. Messy clicks the notification and watches every page; it sends only in a page whose route the click changed to a conversation. Otherwise nothing is sent: the text goes into the message box of a page already showing a conversation with the notification's title, or onto the clipboard. |
| System tray | `KStatusNotifierItem`. The icon is sent by name when Plasma can find it in the standard folders, and as a pixmap otherwise. |
| Task manager badge | The Unity LauncherEntry D-Bus signal. |
| Downloads | A `KJob` registered with KIO's job tracker. Only pages on Facebook/Meta hosts can download. |
| Links | `KIO::OpenUrlJob`, for `http`, `https` and `mailto` only. Facebook's `l.facebook.com` wrapper is unwrapped to decide where a link goes, but the browser is given the wrapped link, so Facebook's unsafe-link warning still applies. |
| Single instance | `KDBusService` (Unique). Launching again raises the running window, using the Wayland activation token. |
| Global shortcut | `KGlobalAccel` action *Show/Hide Messy Window*, with no default key. |
| Start at login | An XDG autostart entry in `~/.config/autostart`. *Start hidden* decides whether the window shows. Older entries with `--hidden` are rewritten at startup. |
| Permissions | Notifications are granted. Clipboard, camera, microphone and screen capture are asked with `KMessageBox`; those grants are forgotten at startup, and capture grants also when a call window closes. Only Facebook/Meta origins can ask. |
| Facebook language | The `locale` cookie on `.facebook.com` plus `Accept-Language`. The first page load waits up to 400 ms for the cookie to be set. |

## How the page integration works

`src/messy.js` runs inside the page in an isolated JavaScript world (`QWebEngineScript::ApplicationWorld`), so Facebook's scripts can't see it. It never sends anything anywhere. Facebook's class names are generated, so the script finds things by ARIA role and layout instead:

- **Chat list:** the `[role=navigation]` beside `[role=main]`.
- **Details card:** never hidden with CSS. Messy presses Facebook's own ⓘ button and reads its state back. The button is the rightmost toggle (`aria-expanded`) in the top row above the conversation.
- **Top bar:** `[role=banner]`, hidden only on `/messages` pages. The space it takes comes from Facebook's `--header-height` variable, which Messy sets to 0 when the bar is hidden.
- **Unread chats:** chat-list rows whose text is bold (weight 600 or more), so it works in every language.
- **Single-pane mode:** in narrow windows Facebook shows the chat list or the conversation, not both. Messy detects this by briefly measuring Facebook's own layout, then leaves the layout to Facebook.

`PageBridge` polls the script's cached results every two seconds, and it keeps working while the window is hidden. Changes to the chat list only mark the unread list stale; it is recomputed on the next poll, so a busy list costs at most one scan every two seconds.

### Opening a chat window's conversation

In a narrow window, a conversation loaded from its own address comes up showing the chat list. So a chat window loads `/messages/` and clicks the conversation's entry in the list, the same way a person would. It tries every half second while the list fills in, and from the third second onwards it also scrolls the list to reach older chats. After about 15 seconds it falls back to the conversation's address. A load-generation counter cancels attempts left over from an earlier load.

### Diagnostics

*Save Diagnostics Report* appends the Qt-side window state and a structure-only page report to `~/.local/share/messy/diagnostics.txt`. The page report lists element roles, sizes, positions and attribute names, never message text, names or labels.

## The chat dock

On Wayland the dock is a layer-shell surface (`wlr-layer-shell`, through LayerShellQt):
- **Placement:** anchored to its edge and to the top and bottom of the screen, on the top layer.
- **Reserved space:** an exclusive zone as wide as the dock. This is what Plasma's panels use: KWin subtracts the zone from the area maximised windows fill and re-fits windows that are already maximised.
- **Keyboard:** keyboard interactivity is on-demand, so the dock takes focus when clicked and never grabs it.

The layer-shell handle is looked up again on every use, never kept. Qt recreates the dock's native window when the first web view joins (it needs a GPU surface), and a kept pointer would outlive the old window.

On X11 the dock is a `_NET_WM_WINDOW_TYPE_DOCK` window with a `_NET_WM_STRUT_PARTIAL` strut. That code is written but hasn't been tested.

While the dock's edge is being dragged, only its width changes. The reserved space is updated once, on release, so KWin doesn't re-fit every maximised window on every pixel.

## Resource use

- Messy uses the system's shared Qt WebEngine, not a bundled Chromium. There's no QML, so the app's own overhead is small.
- The main window, chat windows and call popups share one persistent profile, stored in `~/.local/share/messy/webengine`. The HTTP cache is capped at 96 MB.
- Popups free their renderer as soon as they close.
- Chat windows hidden for five minutes are discarded, and they reload when shown again. They aren't frozen first, because Facebook elects one of its open copies to deliver notifications, and a frozen copy holding that role would swallow them.
- When a window is hidden, Chromium throttles the page's timers and stops rendering it.
- Facebook's chatty JavaScript console output is discarded.
- *Use fewer background processes* (on by default) passes `--renderer-process-limit=1 --process-per-site` and turns off Chromium's spare-renderer and back-forward cache. Site isolation stays on, because it's a security boundary.

Measured on the sign-in page, offscreen: about 275 MB for the main process (which includes Chromium's browser and GPU code), plus about 230 MB for the one renderer. Expect the renderer to grow once you're signed in, because Facebook's chat app is heavy.

## Icons

`icons/` holds original Breeze-style icons. Everything else uses existing Breeze icons by name.

- `sc-apps-io.github.messy.Messy.svg`: the app icon. Two overlapping square-cornered bubbles, slate and Plasma blue, with a white squiggle and a Breeze long shadow. It deliberately looks nothing like Meta's logo.
- `sc-status-…-symbolic.svg` and `…-unread-symbolic.svg`: 22 px monochrome tray icons. They use `ColorScheme-Text` and `ColorScheme-Highlight`, so Plasma recolours them.
- `16-` and `22-actions-…-topbar.svg`: show or hide Facebook's top bar.
- `16-` and `22-actions-…-chat-window.svg`: open a chat in its own window.
- `16-` and `22-actions-…-dock-left/right.svg`: dock a chat to a screen edge. Breeze has no docking icons.
- Drawn at run time by `src/trayart.cpp`, and redrawn when the colour scheme changes:
  - the unread-count badge on the tray icon;
  - the pinned-chat monograms.

## Copyright

Every source file carries an SPDX header naming its copyright holder and licence. The AppStream metadata (`data/messy.metainfo.xml.in`) is CC0-1.0, as AppStream requires.
