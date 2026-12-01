// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "webpage.h"

#include "popupwindow.h"
#include "urlpolicy.h"
#include "webprofile.h"

#include <KIO/JobUiDelegateFactory>
#include <KIO/OpenUrlJob>
#include <KLocalizedString>
#include <KMessageBox>

#include <QPointer>
#include <QTimer>
#include <QWebEngineNewWindowRequest>
#include <QWebEnginePermission>
#include <QWebEngineView>

WebPage::WebPage(QObject *parent, bool isPopup)
    : QWebEnginePage(WebProfile::instance(), parent)
    , m_isPopup(isPopup)
{
    connect(this, &QWebEnginePage::permissionRequested, this, &WebPage::onPermissionRequested);
    connect(this, &QWebEnginePage::newWindowRequested, this, &WebPage::onNewWindowRequested);
}

void WebPage::openExternally(const QUrl &url, QWidget *window)
{
    auto *job = new KIO::OpenUrlJob(url);
    job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, window));
    job->start();
}

QWidget *WebPage::window() const
{
    if (auto *view = qobject_cast<QWebEngineView *>(QWebEngineView::forPage(this))) {
        return view->window();
    }
    return nullptr;
}

bool WebPage::acceptNavigationRequest(const QUrl &rawUrl, NavigationType type, bool isMainFrame)
{
    if (!isMainFrame) {
        return true; // iframes (media players, embeds) stay as Facebook laid them out
    }

    const QUrl target = UrlPolicy::unwrapRedirect(rawUrl);

    if (target.scheme() == QLatin1String("about") || target.scheme() == QLatin1String("data") || target.scheme() == QLatin1String("blob")) {
        return true;
    }

    if (!UrlPolicy::isInternalHost(target)) {
        openExternally(target, window());
        if (m_isPopup && (url().isEmpty() || url().scheme() == QLatin1String("about"))) {
            Q_EMIT popupLeftApp();
        }
        return false;
    }

    // After signing in Facebook lands on the news feed; show chats instead.
    if (!m_isPopup && UrlPolicy::isHomeFeed(target)) {
        QTimer::singleShot(0, this, [this] {
            setUrl(UrlPolicy::chatsUrl());
        });
        return false;
    }

    // A clicked link to another part of Facebook (a profile, a post, a group)
    // belongs in the browser, not in the chat window.
    if (type == NavigationTypeLinkClicked && !UrlPolicy::isMessagingPath(target)) {
        openExternally(target, window());
        return false;
    }

    return true;
}

void WebPage::javaScriptConsoleMessage(JavaScriptConsoleMessageLevel, const QString &, int, const QString &)
{
    // Facebook logs heavily; forwarding it to stderr costs CPU for nothing.
}

void WebPage::onPermissionRequested(QWebEnginePermission permission)
{
    using Type = QWebEnginePermission::PermissionType;

    if (!UrlPolicy::isInternalHost(permission.origin())) {
        permission.deny();
        return;
    }

    switch (permission.permissionType()) {
    case Type::Notifications:
    case Type::ClipboardReadWrite:
        permission.grant();
        return;

    case Type::MediaAudioCapture:
    case Type::MediaVideoCapture:
    case Type::MediaAudioVideoCapture:
    case Type::DesktopVideoCapture:
    case Type::DesktopAudioVideoCapture: {
        QString question;
        switch (permission.permissionType()) {
        case Type::MediaAudioCapture:
            question = i18n("Allow Messenger to use your microphone?");
            break;
        case Type::MediaVideoCapture:
            question = i18n("Allow Messenger to use your camera?");
            break;
        case Type::MediaAudioVideoCapture:
            question = i18n("Allow Messenger to use your camera and microphone?");
            break;
        default:
            question = i18n("Allow Messenger to share your screen?");
            break;
        }
        // Ask asynchronously so the page keeps running while the dialog is open.
        QPointer<WebPage> self(this);
        QTimer::singleShot(0, this, [self, permission, question] {
            if (!self) {
                return;
            }
            const auto answer = KMessageBox::questionTwoActions(self->window(),
                                                                question,
                                                                i18nc("@title:window", "Permission Request"),
                                                                KGuiItem(i18nc("@action:button", "Allow"), QStringLiteral("dialog-ok")),
                                                                KGuiItem(i18nc("@action:button", "Deny"), QStringLiteral("dialog-cancel")));
            if (answer == KMessageBox::PrimaryAction) {
                permission.grant();
            } else {
                permission.deny();
            }
        });
        return;
    }

    default:
        permission.deny();
        return;
    }
}

void WebPage::onNewWindowRequested(QWebEngineNewWindowRequest &request)
{
    const QUrl target = UrlPolicy::unwrapRedirect(request.requestedUrl());

    // A known, outside target: hand it to the browser without creating a page.
    if (target.isValid() && !target.isEmpty() && target.scheme() != QLatin1String("about") && !UrlPolicy::isInternalHost(target)) {
        openExternally(target, window());
        return;
    }

    // Facebook pages that are not messaging (a profile opened in a new tab).
    if (target.isValid() && UrlPolicy::isInternalHost(target) && !UrlPolicy::isMessagingPath(target)) {
        openExternally(target, window());
        return;
    }

    // Calls and other in-app popups (or blank windows filled in by script)
    // get a window of their own sharing this profile. A blank popup is shown
    // only once it reaches a Facebook page (see PopupWindow).
    auto *popup = new PopupWindow(window());
    request.openIn(popup->page());
    if (UrlPolicy::isInternalHost(target)) {
        popup->show();
    }
}
