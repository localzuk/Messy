// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "contextmenu.h"

#include "urlpolicy.h"
#include "webpage.h"

#include <KLocalizedString>

#include <QClipboard>
#include <QGuiApplication>
#include <QMenu>
#include <QWebEngineContextMenuRequest>
#include <QWebEngineView>

void ContextMenu::setupPageActions(QWebEngineView *view)
{
    const std::pair<QWebEnginePage::WebAction, const char *> icons[] = {
        {QWebEnginePage::Undo, "edit-undo"},
        {QWebEnginePage::Redo, "edit-redo"},
        {QWebEnginePage::Cut, "edit-cut"},
        {QWebEnginePage::Copy, "edit-copy"},
        {QWebEnginePage::Paste, "edit-paste"},
        {QWebEnginePage::SelectAll, "edit-select-all"},
        {QWebEnginePage::CopyImageToClipboard, "edit-copy"},
        {QWebEnginePage::DownloadImageToDisk, "document-save"},
        {QWebEnginePage::DownloadMediaToDisk, "document-save"},
        {QWebEnginePage::CopyLinkToClipboard, "edit-copy"},
    };
    for (const auto &[action, icon] : icons) {
        view->page()->action(action)->setIcon(QIcon::fromTheme(QLatin1String(icon)));
    }
}

bool ContextMenu::addPageEntries(QMenu *menu, QWebEngineView *view, QWidget *window)
{
    QWebEngineContextMenuRequest *req = view->lastContextMenuRequest();
    QWebEnginePage *page = view->page();
    if (!req) {
        return false;
    }
    bool added = false;

    // Spelling suggestions first, like the rest of Plasma.
    if (!req->misspelledWord().isEmpty()) {
        const QStringList suggestions = req->spellCheckerSuggestions();
        if (suggestions.isEmpty()) {
            menu->addAction(i18nc("@item:inmenu", "No Suggestions"))->setEnabled(false);
        }
        for (const QString &s : suggestions) {
            QAction *a = menu->addAction(s);
            QFont f = a->font();
            f.setBold(true);
            a->setFont(f);
            QObject::connect(a, &QAction::triggered, page, [page, s] {
                page->replaceMisspelledWord(s);
            });
        }
        menu->addSeparator();
        added = true;
    }

    // Opened through Facebook's link shim, which warns about harmful links;
    // copied as the real address.
    const QUrl rawLink = req->linkUrl();
    const QUrl link = UrlPolicy::unwrapRedirect(rawLink);
    if (link.isValid() && !link.isEmpty()) {
        if (WebPage::canOpenExternally(rawLink)) {
            menu->addAction(QIcon::fromTheme(QStringLiteral("internet-web-browser")), i18nc("@action:inmenu", "Open Link in Web Browser"), window, [window, rawLink] {
                WebPage::openExternally(rawLink, window);
            });
        }
        menu->addAction(QIcon::fromTheme(QStringLiteral("edit-copy")), i18nc("@action:inmenu", "Copy Link Address"), window, [link] {
            QGuiApplication::clipboard()->setText(link.toString());
        });
        menu->addSeparator();
        added = true;
    }

    switch (req->mediaType()) {
    case QWebEngineContextMenuRequest::MediaTypeImage:
        menu->addAction(page->action(QWebEnginePage::CopyImageToClipboard));
        menu->addAction(page->action(QWebEnginePage::DownloadImageToDisk));
        menu->addSeparator();
        added = true;
        break;
    case QWebEngineContextMenuRequest::MediaTypeVideo:
    case QWebEngineContextMenuRequest::MediaTypeAudio:
        menu->addAction(page->action(QWebEnginePage::DownloadMediaToDisk));
        menu->addSeparator();
        added = true;
        break;
    default:
        break;
    }

    if (req->isContentEditable()) {
        for (auto a : {QWebEnginePage::Undo, QWebEnginePage::Redo}) {
            menu->addAction(page->action(a));
        }
        menu->addSeparator();
        for (auto a : {QWebEnginePage::Cut, QWebEnginePage::Copy, QWebEnginePage::Paste}) {
            menu->addAction(page->action(a));
        }
        menu->addSeparator();
        menu->addAction(page->action(QWebEnginePage::SelectAll));
        added = true;
    } else if (!req->selectedText().isEmpty()) {
        menu->addAction(page->action(QWebEnginePage::Copy));
        added = true;
    }
    return added;
}
