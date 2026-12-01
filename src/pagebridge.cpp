// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "pagebridge.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QWebEnginePage>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>

namespace
{
constexpr auto scriptName = "messy";
constexpr quint32 world = QWebEngineScript::ApplicationWorld;
}

PageBridge::PageBridge(QWebEnginePage *page, QObject *parent)
    : QObject(parent)
    , m_page(page)
{
    QFile f(QStringLiteral(":/messy/messy.js"));
    if (f.open(QIODevice::ReadOnly)) {
        m_source = QString::fromUtf8(f.readAll());
    }
    installScript();

    // Polling reads values the script keeps up to date itself, so each tick is
    // a few microseconds of work, and it keeps working while the window is
    // hidden (when the page's own timers are throttled).
    m_poll.setInterval(2000);
    connect(&m_poll, &QTimer::timeout, this, &PageBridge::poll);
    m_poll.start();
    connect(page, &QWebEnginePage::loadFinished, this, &PageBridge::poll);
    connect(page, &QWebEnginePage::loadStarted, this, [this] {
        m_listSeenThisLoad = false;
    });
}

void PageBridge::installScript()
{
    QWebEngineScriptCollection &scripts = m_page->scripts();
    for (const QWebEngineScript &old : scripts.find(QLatin1String(scriptName))) {
        scripts.remove(old);
    }
    // The panel settings ride along with the script so a fresh page load is
    // laid out right from the start, without waiting for a poll.
    const QString configure = QLatin1String("\nwindow.__messy.configure(") + configJson() + QLatin1String(");\n");
    QWebEngineScript script;
    script.setName(QLatin1String(scriptName));
    script.setSourceCode(m_source + configure);
    script.setInjectionPoint(QWebEngineScript::DocumentReady);
    script.setWorldId(world);
    script.setRunsOnSubFrames(false);
    scripts.insert(script);
}

void PageBridge::setPanels(const Panels &panels)
{
    if (panels == m_panels) {
        return;
    }
    m_panels = panels;
    installScript();
    m_page->runJavaScript(QLatin1String("window.__messy && window.__messy.configure(") + configJson() + QLatin1String(")"), world);
}

QString PageBridge::configJson() const
{
    return QStringLiteral("{sidebar: %1, topbar: %2, closeDetails: %3}")
        .arg(m_panels.hideChatList ? u"true" : u"false", m_panels.hideTopBar ? u"true" : u"false", m_panels.closeDetails ? u"true" : u"false");
}

void PageBridge::setDetailsOpen(bool open)
{
    m_page->runJavaScript(QStringLiteral("window.__messy && window.__messy.setDetails(%1)").arg(open ? u"true" : u"false"), world, [this](const QVariant &) {
        // Facebook re-renders the button after a moment; read it back then.
        QTimer::singleShot(300, this, &PageBridge::poll);
    });
}

void PageBridge::diagnostics(const std::function<void(const QString &)> &callback)
{
    m_page->runJavaScript(QStringLiteral("window.__messy ? JSON.stringify(window.__messy.diagnostics(), null, 1) : 'messy.js not loaded'"),
                          world,
                          [callback](const QVariant &v) {
                              callback(v.toString());
                          });
}

void PageBridge::chatName(const std::function<void(const QString &)> &callback)
{
    m_page->runJavaScript(QStringLiteral("window.__messy ? window.__messy.chatName() : document.title"), world, [callback](const QVariant &v) {
        callback(v.toString());
    });
}

void PageBridge::openThread(const QString &path, const std::function<void(bool)> &callback, bool scroll)
{
    const QString arg = QString::fromUtf8(QJsonDocument(QJsonArray{path}).toJson(QJsonDocument::Compact));
    m_page->runJavaScript(QStringLiteral("window.__messy ? window.__messy.openThread(%1[0], %2) : false").arg(arg, scroll ? u"true" : u"false"),
                          world, [this, callback](const QVariant &v) {
        callback(v.toBool());
        poll();
    });
}

void PageBridge::poll()
{
    m_page->runJavaScript(QStringLiteral("window.__messy ? window.__messy.state() : null"), world, [this](const QVariant &v) {
        const QVariantMap state = v.toMap();
        if (state.isEmpty()) {
            return;
        }
        const bool inThread = state.value(QStringLiteral("inThread")).toBool();
        const QString path = state.value(QStringLiteral("path")).toString();
        if (inThread != m_inThread || path != m_path) {
            m_inThread = inThread;
            m_path = path;
            Q_EMIT threadChanged(inThread, path);
        }
        const QVariant d = state.value(QStringLiteral("details"));
        const int details = d.isNull() || !d.isValid() ? -1 : (d.toBool() ? 1 : 0);
        if (details != m_details) {
            m_details = details;
            Q_EMIT detailsChanged(details);
        }
        // Only trust the count while the chat list is on the page.
        if (!state.value(QStringLiteral("listed")).toBool()) {
            return;
        }
        if (!m_listSeenThisLoad) {
            m_listSeenThisLoad = true;
            Q_EMIT listReady();
        }
        const QStringList unread = state.value(QStringLiteral("unread")).toStringList();
        if (!m_haveList || unread != m_unread) {
            m_haveList = true;
            m_unread = unread;
            Q_EMIT unreadChanged(unread);
        }
    });
}
