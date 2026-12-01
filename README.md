<!--
    SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
    SPDX-License-Identifier: GPL-3.0-or-later
-->

# Messy

A lightweight KDE Plasma client for Messenger on Facebook, licensed under GPL-3.0-or-later.

Messy shows `facebook.com/messages` in a QtWebEngine view and connects it to
Plasma. It uses no private APIs and no reverse-engineered protocols: it is the
same web app you'd open in a browser, so it avoids the terms-of-service problems
of unofficial protocol clients. Messy is
not affiliated with or endorsed by Meta Platforms, Inc.

## What makes it Plasma-native

| Feature | How |
|---|---|
| Notifications | Web notifications become Plasma notifications (`KNotification`), so they follow Do Not Disturb and notification history, and each event can be configured in *Configure Notifications…*. If Facebook replaces or retracts a notification, the Plasma one is updated or removed too. |
| Inline reply (opt-in, experimental) | Reply from the notification. Messy opens the conversation in the background and sends only when it can confirm the route changed to that conversation. Otherwise it brings the window forward with your text in the message box, unsent. |
| System tray | `KStatusNotifierItem`, with Breeze-style monochrome icons that follow the colour scheme and an accent-coloured unread dot. |
| Task manager badge | The unread count goes out over the Unity LauncherEntry D-Bus protocol, which Plasma's task manager shows as a badge. |
| Downloads | Attachments and "Save Image" go straight to your Downloads folder, tracked in Plasma's job progress (pause, cancel, *Open*, *Open Containing Folder*). |
| Links | Anything outside messaging opens in your default browser through KIO. Facebook's `l.facebook.com` redirect wrappers are removed first. |
| Window and menus | KXmlGui window with standard KDE actions (Ctrl+Q, F5, zoom, full screen, Ctrl+M menubar, Alt+Home → Chats, configurable shortcuts), a native context menu with spelling suggestions, and a KConfigDialog settings window. |
| Focused conversations | *View → Show Chat List / Show Facebook Top Bar* (Ctrl+Shift+L / T) hide panels around an open conversation. These settings are remembered, and the chat list comes back automatically when no conversation is open. *Show Conversation Details* (Ctrl+Shift+D) presses Facebook's own ⓘ button, so the menu and ⓘ always agree and Facebook remembers the choice. |
| Chat windows | *Chat → Open Chat in New Window* (Ctrl+Shift+N) opens a conversation in a window of its own. You can have several open at once. See [Chat windows](#chat-windows). |
| Docked chats | Dock one or two chats, one above the other, along the left or right edge of the screen. Like a Plasma panel, the dock reserves its width, so maximised windows shrink to fit beside it. See [Docking](#docking). |
| Pinned chats | *Chat → Pin Chat to System Tray* (Ctrl+Shift+P) gives a conversation its own tray entry: a speech-bubble monogram of its initial that gains an accent dot when unread. Click it to open that chat's window, click again to hide it. Right-click to open, dock or unpin. |
| Unread count | The tray icon shows the number of unread chats (9+ above nine), counted from the chat list. It drops as soon as each chat is read, here or on another device. |
| Facebook language | Signed-out pages use your system language instead of one guessed from your location. *Settings → Facebook Language* switches it, grouped by region, with your desktop languages at the top. Signed in, Facebook uses your account's language, and *Facebook Account Language…* opens that setting. |
| Global shortcut | *Show/Hide Messy Window* is listed under System Settings → Shortcuts, with no default key. |
| Single instance | `KDBusService`: launching again raises the running window, using the Wayland activation token. |
| Start at login | Settings → General writes an XDG autostart entry that starts Messy hidden in the tray. |
| Camera, mic, screen sharing | Asked once with a KDE dialog, then remembered. Only Facebook/Meta origins can ask at all. |

## Chat windows

Each conversation can have a window of its own, opened with *Chat → Open Chat in New Window*, its pinned tray entry, or the right-click menu. A chat window shows only the conversation: the chat list and Facebook's top bar are hidden, and the details card is closed when the conversation opens.

A small toolbar along the top of each chat window holds its options:

| Button | Shortcut | What it does |
|---|---|---|
| Pin / Unpin | Ctrl+Shift+P | Adds or removes this chat's system tray entry. |
| Dock (menu) | Meta+Alt+Shift+← / → / ↓ | *Dock to Left Edge*, *Dock to Right Edge* or *Undock*. See [Docking](#docking). |
| Conversation details | Ctrl+Shift+D | Opens or closes the details card. It follows Facebook's ⓘ button too. |
| Chat list | Ctrl+Shift+L | Shows the chat list beside the conversation. |
| Facebook top bar | Ctrl+Shift+T | Shows Facebook's search and menu bar. |
| Show in Main Window (right side) | | Opens the same conversation in Messy's main window. |

- The chat list and top bar choices, and the window size, are remembered for each conversation separately. A new chat window starts at the size you last used.
- The same options are in the right-click menu, along with *Show Toolbar* for hiding the toolbar in every chat window. The shortcuts keep working while the toolbar is hidden.
- Ctrl+W or the close button hides the window rather than destroying it, so reopening is instant. Clicking a pinned chat's tray entry while its window is in front hides it.
- If more than one copy of Facebook announces the same message, you get one Plasma notification.
- **Opening the conversation:** a chat window opens its own conversation by itself. It loads the chat list and clicks the conversation's entry, the same way you would. It keeps looking every half second while the list fills in, and scrolls down to reach older chats. Only after about 15 seconds does it fall back to the conversation's address. This matters in narrow windows, where Facebook shows one pane at a time: a conversation opened from its address there shows the chat list instead.
- **Narrow windows:** in a narrow window (or the dock), Facebook itself switches between the chat list and the conversation, so the Chat List button has no effect there. Widen the window to see both side by side.
- **Diagnostics:** if a chat window shows the wrong thing or nothing at all, *Save Diagnostics Report* in its right-click menu (or *Help → Save Diagnostics Report* in the main window) appends a report to `~/.local/share/messy/diagnostics.txt`. The report covers only the page's structure: element roles, sizes and positions, never message text or names.

**Memory:** every chat window runs its own copy of Facebook's web app, so each open one adds roughly what the main window's page uses. A chat window that has been hidden for five minutes is discarded, freeing that memory, and reloads in a couple of seconds when shown again. Hidden windows aren't frozen straight away: Facebook elects one of its open copies to deliver notifications, and a frozen copy holding that role would swallow them.

## Docking

A chat can be docked to the left or right edge of the screen from its toolbar's Dock button, its right-click menu, or a pinned chat's tray menu. The dock holds up to two chats, one above the other:

- **Choosing a side.** The first chat docked decides the side. Docking another chat on the opposite side moves the whole dock there, with both chats in it.
- **Room for two.** A second chat goes below the first, and the line between them can be dragged. A third can't be docked until one of the two leaves.
- **Width.** Drag the dock's inner edge. Maximised windows are re-fitted when you let go, not continuously while you drag.
- **Leaving.** *Undock* moves a chat back into a window of its own, at that window's old size. Closing a docked chat (Ctrl+W) takes it out of the dock and hides it. When the dock is empty it disappears and gives the space back.
- **Restarting.** Docked chats, the side, the width and the split are remembered and come back when Messy starts.
- **Pinned entries.** Clicking a docked chat's tray entry focuses it rather than hiding it.

**How the space is reserved.** On Wayland the dock is a layer-shell surface (`wlr-layer-shell`, through LayerShellQt) anchored to its edge, with an exclusive zone as wide as the dock. This is the same mechanism Plasma's own panels use. KWin subtracts the zone from the area maximised windows fill, so windows that are already maximised are re-fitted straight away, and windows maximised later fit beside the dock. Tiling and snapping also respect it. On X11 the dock is a `_NET_WM_WINDOW_TYPE_DOCK` window with a `_NET_WM_STRUT_PARTIAL` strut, the X11 equivalent (not yet tested).

The dock goes on the screen the chat window was on. It stays above normal windows and takes keyboard focus when clicked, so you can type in it as normal. Video calls can't go full screen inside it; undock the chat first.

## Resource use

- Messy uses the system's shared Qt WebEngine instead of bundling its own Chromium like Electron apps do. With no QML, the app's own overhead is small.
- One persistent profile is shared by the main window, chat windows and call popups. Popups free their renderer as soon as they close. Chat windows hidden for five minutes are discarded (see [Chat windows](#chat-windows)).
- When the window is hidden in the tray, Chromium throttles the page's timers and stops rendering it.
- Facebook's very chatty JavaScript console output is discarded instead of being logged.
- The HTTP cache is capped at 96 MB.
- *Advanced → Use fewer background processes* (on by default) passes
  `--renderer-process-limit=1 --process-per-site` and turns off Chromium's spare-renderer and back-forward cache. Site isolation is left on, because it's a security boundary.
  On the sign-in page this made no measurable difference. Any saving only shows up when Facebook would otherwise start extra renderers.

Measured on the sign-in page, offscreen: about 275 MB for the main process (which includes Chromium's browser and GPU code) plus about 230 MB for the one renderer. Expect the renderer to grow once you're signed in, because Facebook's chat app is heavy. That cost belongs to the web app, not the wrapper.

## Building

Needs Qt ≥ 6.8 (Widgets, DBus, WebEngine) and KDE Frameworks ≥ 6.5 (CoreAddons, Config, ConfigWidgets, Crash, DBusAddons, GlobalAccel, I18n, KIO, Notifications, NotifyConfig, StatusNotifierItem, WindowSystem, XmlGui), plus LayerShellQt from Plasma (`layer-shell-qt`) for the chat dock. The project also needs Extra CMake Modules.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$HOME/.local
```

```bash
cmake --build build -j
```

```bash
cmake --install build
```

Installing matters: the icons, notification events (`messy.notifyrc`) and desktop file are looked up from the install location. To try a build without installing, install it to a staging folder and add that folder to `XDG_DATA_DIRS`:

```bash
cmake --install build --prefix build/stage && XDG_DATA_DIRS=$PWD/build/stage/share:/usr/share build/stage/bin/messy
```

GitHub Actions builds every push to `main` and every pull request in an Arch Linux container (`.github/workflows/build.yml`). It also validates the desktop file and the AppStream metadata.

The application id is `io.github.messy.Messy`. If you publish under your own domain, change it with `-DMESSY_APP_ID=…` and rename the icon files and the ids in `src/messy.notifyrc` to match.

## Icons

`icons/` contains original Breeze-style icons. Everything else uses existing Breeze icons by name.

- `sc-apps-io.github.messy.Messy.svg`: the app icon. Two overlapping square-cornered bubbles (slate and Plasma blue) with a white "messy" squiggle and a Breeze long shadow. It deliberately looks nothing like Meta's logo.
- `sc-status-…-symbolic.svg` and `…-unread-symbolic.svg`: 22 px monochrome tray icons. They use `ColorScheme-Text` and `ColorScheme-Highlight` so Plasma recolours them.
- `16-` and `22-actions-…-topbar.svg`: show/hide Facebook's top bar. A frame with a solid top strip and a chevron, built like Breeze's `sidebar-expand-left/right`.
- `16-` and `22-actions-…-chat-window.svg`: open a chat in its own window. A narrow window holding a speech bubble.
- `16-` and `22-actions-…-dock-left/right.svg`: dock a chat to a screen edge. A screen frame with a solid strip on one side, holding a small speech bubble. Breeze has no docking icons.
- Drawn at run time (`src/trayart.cpp`), in the colour scheme's colours and redrawn when it changes:
  - the unread-count badge on the tray icon;
  - pinned-chat monograms: the chat's initial in a 1 px speech bubble, with the accent unread dot.

## Layout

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
src/chatwindow.*        per-conversation windows, their toolbar, discard timer
src/pinnedchats.*       pinned chats and their tray entries
src/trayart.*           run-time tray artwork (badge, monograms)
src/pagebridge.*        talks to messy.js: panels, details, unread, switching chats
src/messy.js            in-page script (isolated world): layout, unread detection
src/contextmenu.*       right-click menu shared by all windows
src/sitelanguage.*      Facebook language choice and regions
src/settingsdialog.*    KConfigDialog pages
src/messy.kcfg          settings schema (KConfigXT)
```

## How the page integration works

`src/messy.js` runs inside the page in an isolated JavaScript world, so Facebook's scripts can't see it. It never sends anything anywhere. Facebook's class names are generated, so it finds things by ARIA role and layout instead:

- **Chat list:** the `[role=navigation]` beside `[role=main]`.
- **Details card:** never hidden with CSS. Messy presses Facebook's own ⓘ button, the rightmost toggle (`aria-expanded`) in the conversation header, and reads its state back.
- **Top bar:** `[role=banner]`. The space it occupies comes from Facebook's `--header-height` variable, which Messy sets to 0 when the bar is hidden.
- **Unread chats:** chat-list rows whose text is bold (weight 600 or more). This works in every language.

Messy polls the cached results every two seconds, which costs microseconds and keeps working while the window is hidden.

## Known limits

- Unread chats are counted from the rows Facebook has rendered in the chat list, which usually covers the top couple of dozen chats. An unread chat further down won't be counted until it moves up. Until the chat list first appears, the count falls back to the `(N)` in the page title.
- Panel hiding, the details toggle and unread detection rely on Facebook's ARIA roles and layout. They were checked against the live page structure in December 2026. If Facebook redesigns the page they may need adjusting; nothing else in Messy depends on them.
- Pinned chats only know whether a chat is unread, not how many messages it has, so they show a dot rather than a number.
- Inline reply depends on Facebook's message-box markup. It's off by default, and when anything looks wrong it leaves the text unsent rather than risk sending it to the wrong conversation.
- The chat dock's X11 version (a dock window with a strut) is written but hasn't been tested; the Wayland version has.
- Calls and screen sharing open in their own window but haven't been tested yet. Screen sharing on Wayland depends on QtWebEngine's xdg-desktop-portal support.

## Copyright and licence

Copyright © 2026 Tony Ayre <me@tonyayre.net>

Messy is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version. See [LICENSE](LICENSE).

Every source file carries an SPDX header naming its copyright holder and licence. The AppStream metadata (`data/messy.metainfo.xml.in`) is CC0-1.0, as AppStream requires.

Messy is not affiliated with or endorsed by Meta Platforms, Inc. "Facebook" and "Messenger" are trademarks of Meta Platforms, Inc.
