<!--
    SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
    SPDX-License-Identifier: GPL-3.0-or-later
-->

# Messy

**Messenger for the KDE Plasma desktop.**

Messy puts your Facebook Messenger chats in a lightweight app that feels at home on Plasma. You get proper desktop notifications, a tray icon with an unread count, and chats that can live in their own windows or be docked to the side of your screen.

Under the hood it's the same Messenger you'd use in a web browser, so you sign in with your normal Facebook account and nothing unofficial happens to your messages.

> Messy is an independent, free and open-source project. It is not made by, affiliated with or endorsed by Meta.

## What you can do

- **Get notified like any other app:** new messages arrive as Plasma notifications, and they respect Do Not Disturb.
- **See what's unread at a glance:** the tray icon and the task manager both show how many chats are waiting.
- **Focus on one conversation:** hide the chat list, Facebook's top bar and the details panel.
- **Pop chats out:** open any conversation in a small window of its own, and keep several open at once.
- **Pin favourite chats to the tray:** each pinned chat gets its own tray icon, which lights up when there's something new.
- **Dock chats to the side of your screen:** keep one or two chats along the left or right edge. Maximised windows make room for them automatically.
- **Use your language:** Messy follows your system language, and you can switch it from the Settings menu.
- **Links and downloads:** links open in your normal browser, and downloads go to your Downloads folder with Plasma's progress bar.

## Installing

### Arch Linux, CachyOS, Manjaro and other Arch-based systems

Download or clone this repository, then run:

```bash
cd packaging/arch && makepkg -si
```

This builds a `messy-git` package and installs it. Messy then appears in your app launcher. To remove it later:

```bash
sudo pacman -R messy-git
```

### Other systems

Messy needs a recent Plasma 6 desktop (Qt 6.8 or later, KDE Frameworks 6.5 or later). Build instructions are in [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md#building).

## Getting started

1. Open **Messy** from your app launcher and sign in to Facebook.
2. Your chats appear as they do on the web. Close the window and Messy keeps running in the system tray, so you still get notifications.
3. Have a look at **Settings → Configure Messy** to start Messy when you log in, choose what notifications show, and more.

## Chat windows

Open a conversation in its own window with **Chat → Open Chat in New Window** (Ctrl+Shift+N). Chat windows show just the conversation, so they can be small.

The buttons along the top of a chat window:

| Button | What it does |
|---|---|
| Pin | Adds this chat to the system tray. |
| Dock | Docks this chat to the left or right edge of the screen, or undocks it. |
| Details | Shows or hides the panel about the person or group. |
| Chat list | Shows your other chats beside this one (in a wide enough window). |
| Top bar | Shows Facebook's search and menu bar. |
| Show in Main Window | Opens this conversation in Messy's main window. |

Hover over any button to see its name and keyboard shortcut. The same options are in the right-click menu, where you can also hide the toolbar. Each chat window remembers its own size and settings.

## Pinned chats

Pin a chat you use often with the **Pin** button or **Chat → Pin Chat to System Tray** (Ctrl+Shift+P). It gets its own tray icon showing the first letter of its name, with a dot when there are unread messages.

- **Left-click** the icon to open the chat, and click again to hide it.
- **Right-click** it to dock or unpin it.

## Docking chats to the screen edge

Dock a chat with its **Dock** button, or right-click its tray icon. Choose the left or right edge:
- Up to **two chats** fit in the dock, one above the other. Drag the line between them to share the space.
- **Drag the dock's inner edge** to make it wider or narrower.
- **Maximised windows make room** for the dock, just as they do for a Plasma panel.
- Choose **Undock** to put a chat back in its own window. When the dock is empty, it disappears and gives the space back.
- Docked chats are still there next time you start Messy.

## Keyboard shortcuts

| Shortcut | Action |
|---|---|
| Ctrl+Shift+N | Open the current chat in a new window |
| Ctrl+Shift+P | Pin or unpin the current chat |
| Ctrl+Shift+L | Show or hide the chat list |
| Ctrl+Shift+D | Show or hide conversation details |
| Ctrl+Shift+T | Show or hide Facebook's top bar |
| Meta+Alt+Shift+← / → | Dock a chat window to the left or right edge |
| Meta+Alt+Shift+↓ | Undock a chat |
| Alt+Home | Go to your chats |
| Ctrl+W | Close a chat window (it reopens instantly) |
| Ctrl+Q | Quit Messy |

You can change these under **Settings → Configure Keyboard Shortcuts**. You can also set a system-wide key to show or hide Messy in **System Settings → Shortcuts**.

## Privacy

- **Sign-in:** you sign in to Facebook directly, exactly as in a browser. Messy never sees or stores your password.
- **No data collection:** Messy doesn't collect, send or share anything of its own. It talks only to Facebook.
- **Links:** anything that isn't part of Messenger opens in your own web browser.
- **Camera and microphone:** Messy asks you once before Facebook can use them.

## Troubleshooting

- **A chat window shows the chat list instead of the conversation.** Give it a few seconds; Messy opens the right conversation once the list has loaded. In a very narrow window Facebook shows only one thing at a time, so widen the window if you want the list and the chat side by side.
- **Something looks broken after a Facebook update.** Right-click in the window and choose **Save Diagnostics Report**, then attach `~/.local/share/messy/diagnostics.txt` to a bug report. The report describes the page's layout only, never your messages or contacts' names.
- **Messy is using a lot of memory.** Each open chat window runs its own copy of Messenger. Chat windows you've closed free their memory after five minutes.

## Known limitations

- The unread count only covers the chats near the top of your list, usually the most recent couple of dozen.
- Pinned chats show a dot for unread messages, not a number.
- Replying from a notification is experimental and off by default. Turn it on in **Settings → Configure Messy → Notifications**.
- Video calls and screen sharing haven't been fully tested. Video can't go full screen inside the dock, so undock the chat first.
- Docking is tested on Wayland only, not yet on X11.
- If Facebook redesigns Messenger, some features, such as hiding panels and counting unread chats, may need an update.

## For developers

How Messy is built, how it works inside, and how to contribute: see [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

## Licence

Copyright © 2026 Tony Ayre <me@tonyayre.net>

Messy is free software, released under the [GNU General Public License](LICENSE), version 3 or (at your option) any later version.

"Facebook" and "Messenger" are trademarks of Meta Platforms, Inc.
