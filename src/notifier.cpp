// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "notifier.h"

#include "config-messy.h"
#include "messysettings.h"

#include <KLocalizedString>
#include <KNotification>
#include <KNotificationReplyAction>
#include <KWindowSystem>

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPixmap>
#include <QRegularExpression>
#include <QTimer>
#include <QWebEngineNotification>
#include <QWebEnginePage>
#include <QWebEngineProfile>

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
}

Notifier::Notifier(QWebEnginePage *page, QObject *parent)
    : QObject(parent)
    , m_page(page)
{
    page->profile()->setNotificationPresenter([this](std::unique_ptr<QWebEngineNotification> n) {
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
        web->click();
        Q_EMIT activateRequested();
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
    connect(n, &KNotification::closed, this, [web] {
        web->close();
    });

    if (!web->tag().isEmpty()) {
        m_byTag.insert(web->tag(), n);
    }
    web->show();
    n->sendEvent();
}

// Inline reply. The web app has no API for sending, so this opens the
// conversation the notification belongs to, types into its message box and
// presses Enter. It only sends when it can tell the right conversation opened;
// otherwise it leaves the text in the box and brings the window forward so
// nothing goes to the wrong person.
void Notifier::reply(const std::shared_ptr<QWebEngineNotification> &web, const QString &text)
{
    if (text.trimmed().isEmpty()) {
        return;
    }

    const QString startPath = m_page->url().path();
    web->click();

    struct State {
        int tries = 0;
        QString lastPath;
        int stableTicks = 0;
    };
    auto state = std::make_shared<State>();
    auto *timer = new QTimer(this);
    timer->setInterval(250);

    const QString textJson = QString::fromUtf8(QJsonDocument(QJsonArray{text}).toJson(QJsonDocument::Compact));

    auto fail = [this](const QString &prefill) {
        // Put the text in place without sending and let the user check it.
        if (!prefill.isEmpty()) {
            const QString js = QStringLiteral("(() => { const c = %1; if (!c || c.innerText.trim().length) return false;"
                                              " c.focus(); document.execCommand('insertText', false, %2[0]); return true; })()")
                                   .arg(QLatin1String(composerJs), prefill);
            m_page->runJavaScript(js);
        }
        Q_EMIT activateRequested();
    };

    connect(timer, &QTimer::timeout, this, [this, timer, state, startPath, textJson, fail] {
        if (++state->tries > 32) { // ~8 s
            timer->deleteLater();
            fail(textJson);
            return;
        }
        const QString probe = QStringLiteral("(() => { const c = %1; return [location.pathname, !!c, c ? c.innerText.trim().length : -1]; })()")
                                  .arg(QLatin1String(composerJs));
        m_page->runJavaScript(probe, [this, timer, state, startPath, textJson, fail](const QVariant &result) {
            if (!timer->isActive()) {
                return;
            }
            const QVariantList r = result.toList();
            if (r.size() != 3) {
                return;
            }
            const QString path = r.at(0).toString();
            const bool composerReady = r.at(1).toBool();
            const int existingLength = r.at(2).toInt();

            // Wait for the route to settle on a conversation.
            if (path != state->lastPath) {
                state->lastPath = path;
                state->stableTicks = 0;
                return;
            }
            if (++state->stableTicks < 2 || !isThreadPath(path) || !composerReady) {
                return;
            }
            timer->stop();
            timer->deleteLater();

            // Unchanged route: either the conversation was already open or the
            // click did nothing. Can't tell which, so don't send.
            if (path == startPath || existingLength > 0) {
                fail(existingLength > 0 ? QString() : textJson);
                return;
            }

            const QString send = QStringLiteral(
                                     "(() => { const c = %1; if (!c) return false; c.focus();"
                                     " document.execCommand('insertText', false, %2[0]);"
                                     " if (c.innerText.trim() !== %2[0].trim()) return false;"
                                     " c.dispatchEvent(new KeyboardEvent('keydown', {key: 'Enter', code: 'Enter', keyCode: 13, which: 13, bubbles: true, "
                                     "cancelable: true}));"
                                     " return true; })()")
                                     .arg(QLatin1String(composerJs), textJson);
            m_page->runJavaScript(send, [this, fail](const QVariant &sent) {
                if (!sent.toBool()) {
                    fail(QString());
                    return;
                }
                // If the box still holds the text, Enter was not taken as "send".
                QTimer::singleShot(1200, this, [this, fail] {
                    m_page->runJavaScript(QStringLiteral("(() => { const c = %1; return c ? c.innerText.trim().length : 0; })()").arg(QLatin1String(composerJs)),
                                          [fail](const QVariant &len) {
                                              if (len.toInt() > 0) {
                                                  fail(QString());
                                              }
                                          });
                });
            });
        });
    });
    timer->start();
}
