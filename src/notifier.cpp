// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "notifier.h"

#include "config-messy.h"
#include "messysettings.h"
#include "webpage.h"

#include <KLocalizedString>
#include <KNotification>
#include <KNotificationReplyAction>
#include <KWindowSystem>

#include <QClipboard>
#include <QDateTime>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPixmap>
#include <QRegularExpression>
#include <QTimer>
#include <QWebEngineNotification>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineScript>

namespace
{
// The message box Facebook renders for the open conversation.
constexpr auto composerJs =
    "(document.querySelector('div[role=\"main\"] div[contenteditable=\"true\"][role=\"textbox\"]')"
    " || document.querySelector('div[contenteditable=\"true\"][role=\"textbox\"]'))";

bool isThreadPath(const QString &path)
{
    static const QRegularExpression re(QStringLiteral("^/messages/(e2ee/)?t/[^/]+"));
    return re.match(path).hasMatch();
}

// Each copy of Facebook's app and where it was before a notification was
// clicked, to tell afterwards which one the click moved.
struct Route {
    QPointer<QWebEnginePage> page;
    QString startPath;
    QString lastPath;
    int stableTicks = 0;
};

QList<Route> currentRoutes()
{
    QList<Route> routes;
    for (WebPage *page : WebPage::appPages()) {
        if (page->lifecycleState() == QWebEnginePage::LifecycleState::Active) {
            routes.append({page, page->url().path(), QString(), 0});
        }
    }
    return routes;
}
}

Notifier::Notifier(QWebEnginePage *mainPage, QObject *parent)
    : QObject(parent)
    , m_mainPage(mainPage)
{
    mainPage->profile()->setNotificationPresenter([this](std::unique_ptr<QWebEngineNotification> n) {
        present(std::move(n));
    });
}

void Notifier::present(std::unique_ptr<QWebEngineNotification> webNotification)
{
    if (!MessySettings::notificationsEnabled()) {
        return;
    }

    std::shared_ptr<QWebEngineNotification> web(std::move(webNotification));

    // With chat windows open there can be several copies of Facebook's app;
    // if more than one announces the same message, show it once.
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString key = web->title() + QLatin1Char('\n') + web->message();
    for (auto it = m_recent.begin(); it != m_recent.end();) {
        it = now - it.value() > 5000 ? m_recent.erase(it) : std::next(it);
    }
    if (m_recent.contains(key)) {
        return;
    }
    m_recent.insert(key, now);

    // Facebook re-sends a notification with the same tag as a conversation
    // gets more messages; replace the old popup instead of stacking them.
    if (!web->tag().isEmpty()) {
        if (QPointer<KNotification> old = m_byTag.take(web->tag())) {
            old->close();
        }
    }

    auto *n = new KNotification(QStringLiteral("newMessage"));
    if (MessySettings::showMessagePreview()) {
        n->setTitle(web->title());
        n->setText(web->message().toHtmlEscaped());
        const QImage avatar = web->icon();
        if (!avatar.isNull()) {
            n->setPixmap(QPixmap::fromImage(avatar));
        } else {
            n->setIconName(QStringLiteral(MESSY_APP_ID));
        }
    } else {
        n->setTitle(i18nc("@title notification", "New message"));
        n->setIconName(QStringLiteral(MESSY_APP_ID));
    }

    QPointer<KNotification> guard(n);
    KNotificationAction *open = n->addDefaultAction(i18nc("@action:button", "Open"));
    connect(open, &KNotificationAction::activated, this, [this, web, guard] {
        // Wayland only lets us raise the window with the token Plasma handed over.
        if (guard) {
            KWindowSystem::setCurrentXdgActivationToken(guard->xdgActivationToken());
        }
        this->open(web);
    });

    if (MessySettings::inlineReply()) {
        auto replyAction = std::make_unique<KNotificationReplyAction>(i18nc("@action:button", "Reply"));
        replyAction->setPlaceholderText(i18nc("@info:placeholder", "Reply…"));
        connect(replyAction.get(), &KNotificationReplyAction::replied, this, [this, web](const QString &text) {
            reply(web, text);
        });
        n->setReplyAction(std::move(replyAction));
    }

    // Facebook retracts notifications once the message has been read elsewhere.
    connect(web.get(), &QWebEngineNotification::closed, this, [guard] {
        if (guard) {
            guard->close();
        }
    });
    const QString tag = web->tag();
    connect(n, &KNotification::closed, this, [this, web, tag, guard] {
        web->close();
        if (!tag.isEmpty() && m_byTag.value(tag) == guard) {
            m_byTag.remove(tag);
        }
    });

    if (!tag.isEmpty()) {
        m_byTag.insert(tag, n);
    }
    web->show();
    n->sendEvent();
}

// Facebook's click handler switches whichever copy of its app sent the
// notification to the conversation. Bring forward the window it moved, or the
// main window if none did (the conversation was already showing).
void Notifier::open(const std::shared_ptr<QWebEngineNotification> &web)
{
    auto routes = std::make_shared<QList<Route>>(currentRoutes());
    web->click();

    auto *timer = new QTimer(this);
    timer->setInterval(100);
    auto ticks = std::make_shared<int>(0);
    connect(timer, &QTimer::timeout, this, [this, timer, routes, ticks] {
        for (const Route &r : std::as_const(*routes)) {
            if (r.page && r.page->url().path() != r.startPath) {
                timer->deleteLater();
                Q_EMIT activateRequested(r.page);
                return;
            }
        }
        if (++*ticks >= 5) {
            timer->deleteLater();
            Q_EMIT activateRequested(m_mainPage);
        }
    });
    timer->start();
}

// Inline reply. The web app has no API for sending, so this clicks the
// notification (which opens its conversation in the copy of the app that sent
// it), types into that page's message box and presses Enter. It only sends in
// a page it saw move to a conversation because of the click. Otherwise nothing
// is sent: the text goes into the message box of a page already showing a
// conversation of the notification's name, or else onto the clipboard.
void Notifier::reply(const std::shared_ptr<QWebEngineNotification> &web, const QString &text)
{
    if (text.trimmed().isEmpty()) {
        return;
    }

    struct State {
        QList<Route> routes = currentRoutes();
        int tries = 0;
        bool done = false;
    };
    auto state = std::make_shared<State>();
    web->click();

    auto *timer = new QTimer(this);
    timer->setInterval(250);
    const QString textJson = QString::fromUtf8(QJsonDocument(QJsonArray{text}).toJson(QJsonDocument::Compact));
    const QString chatName = web->title();
    const QString probe = QStringLiteral("(() => { const c = %1; return [location.pathname, !!c, c ? c.innerText.trim().length : -1]; })()")
                              .arg(QLatin1String(composerJs));

    connect(timer, &QTimer::timeout, this, [this, timer, state, textJson, text, chatName, probe] {
        if (state->done) {
            return;
        }
        if (++state->tries > 32) { // ~8 s, and no page moved
            state->done = true;
            timer->deleteLater();
            replyUnconfirmed(chatName, text);
            return;
        }
        for (int i = 0; i < state->routes.size(); ++i) {
            QWebEnginePage *page = state->routes.at(i).page;
            if (!page) {
                continue;
            }
            page->runJavaScript(probe, [this, timer, state, textJson, i](const QVariant &result) {
                if (state->done) {
                    return;
                }
                const QVariantList r = result.toList();
                if (r.size() != 3) {
                    return;
                }
                Route &route = state->routes[i];
                if (!route.page) {
                    return;
                }
                const QString path = r.at(0).toString();
                const bool composerReady = r.at(1).toBool();
                const int existingLength = r.at(2).toInt();

                // Wait for the route to settle on a conversation, and only
                // trust a page the click actually moved: an unchanged page
                // may be showing someone else entirely.
                if (path != route.lastPath) {
                    route.lastPath = path;
                    route.stableTicks = 0;
                    return;
                }
                if (++route.stableTicks < 2 || path == route.startPath || !isThreadPath(path) || !composerReady) {
                    return;
                }
                state->done = true;
                timer->deleteLater();

                if (existingLength > 0) {
                    // A draft is already there; leave it alone for the user.
                    Q_EMIT activateRequested(route.page);
                    return;
                }
                send(route.page, textJson);
            });
        }
    });
    timer->start();
}

void Notifier::send(QWebEnginePage *page, const QString &textJson)
{
    const QString js = QStringLiteral(
                           "(() => { const c = %1; if (!c) return false; c.focus();"
                           " document.execCommand('insertText', false, %2[0]);"
                           " if (c.innerText.trim() !== %2[0].trim()) return false;"
                           " c.dispatchEvent(new KeyboardEvent('keydown', {key: 'Enter', code: 'Enter', keyCode: 13, which: 13, bubbles: true, "
                           "cancelable: true}));"
                           " return true; })()")
                           .arg(QLatin1String(composerJs), textJson);
    QPointer<QWebEnginePage> guard(page);
    page->runJavaScript(js, [this, guard](const QVariant &sent) {
        if (!guard) {
            return;
        }
        if (!sent.toBool()) {
            Q_EMIT activateRequested(guard);
            return;
        }
        // If the box still holds the text, Enter was not taken as "send".
        QTimer::singleShot(1200, this, [this, guard] {
            if (!guard) {
                return;
            }
            guard->runJavaScript(QStringLiteral("(() => { const c = %1; return c ? c.innerText.trim().length : 0; })()").arg(QLatin1String(composerJs)),
                                 [this, guard](const QVariant &len) {
                                     if (guard && len.toInt() > 0) {
                                         Q_EMIT activateRequested(guard);
                                     }
                                 });
        });
    });
}

// No page moved, so the conversation may already have been open somewhere,
// or the click did nothing. Put the text in the box of a page that shows a
// conversation by the notification's name; failing that, on the clipboard.
void Notifier::replyUnconfirmed(const QString &chatName, const QString &text)
{
    const QString textJson = QString::fromUtf8(QJsonDocument(QJsonArray{text}).toJson(QJsonDocument::Compact));
    const QString prefill = QStringLiteral("(() => { const c = %1; if (!c || c.innerText.trim().length) return false;"
                                           " c.focus(); document.execCommand('insertText', false, %2[0]); return true; })()")
                                .arg(QLatin1String(composerJs), textJson);

    struct State {
        QList<QPointer<QWebEnginePage>> pages;
        int pending = 0;
        bool done = false;
    };
    auto state = std::make_shared<State>();
    for (WebPage *page : WebPage::appPages()) {
        if (page->lifecycleState() == QWebEnginePage::LifecycleState::Active && isThreadPath(page->url().path())) {
            state->pages.append(page);
        }
    }

    auto fallback = [this, text] {
        QGuiApplication::clipboard()->setText(text);
        KNotification::event(KNotification::Notification,
                             i18nc("@title notification", "Reply not sent"),
                             i18nc("@info", "Messy couldn't tell which conversation the message came from, so your reply was copied to the clipboard."),
                             QStringLiteral(MESSY_APP_ID));
        Q_EMIT activateRequested(m_mainPage);
    };
    if (chatName.isEmpty() || state->pages.isEmpty()) {
        fallback();
        return;
    }

    state->pending = state->pages.size();
    for (const QPointer<QWebEnginePage> &page : std::as_const(state->pages)) {
        // chatName() lives in messy.js, in Messy's own script world.
        page->runJavaScript(QStringLiteral("window.__messy ? window.__messy.chatName() : ''"),
                            QWebEngineScript::ApplicationWorld,
                            [this, state, page, chatName, prefill, fallback](const QVariant &name) {
                                --state->pending;
                                if (state->done) {
                                    return;
                                }
                                if (page && name.toString() == chatName) {
                                    state->done = true;
                                    QPointer<QWebEnginePage> guard(page);
                                    page->runJavaScript(prefill, [this, guard, fallback](const QVariant &filled) {
                                        if (guard && filled.toBool()) {
                                            Q_EMIT activateRequested(guard);
                                        } else {
                                            fallback();
                                        }
                                    });
                                    return;
                                }
                                if (state->pending == 0) {
                                    state->done = true;
                                    fallback();
                                }
                            });
    }
}
