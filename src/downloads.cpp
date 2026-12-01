// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "downloads.h"

#include <KFileUtils>
#include <KIO/JobTracker>
#include <KJobTrackerInterface>
#include <KLocalizedString>

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QWebEngineDownloadRequest>
#include <QWebEngineProfile>
#include <QWebEnginePage>

#include "urlpolicy.h"

void Downloads::install(QWebEngineProfile *profile)
{
    QObject::connect(profile, &QWebEngineProfile::downloadRequested, profile, [](QWebEngineDownloadRequest *request) {
        // Only Messenger's own pages save files; a page that has left
        // Facebook (or none at all) can't drop files into Downloads.
        if (!request->page() || !UrlPolicy::isInternalHost(request->page()->url())) {
            request->cancel();
            request->deleteLater();
            return;
        }
        QString dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        if (dir.isEmpty()) {
            dir = QDir::homePath();
        }
        QString name = request->downloadFileName();
        if (QFileInfo::exists(dir + QLatin1Char('/') + name)) {
            name = KFileUtils::suggestName(QUrl::fromLocalFile(dir + QLatin1Char('/')), name);
        }
        request->setDownloadDirectory(dir);
        request->setDownloadFileName(name);
        request->accept();

        auto *job = new DownloadJob(request);
        KIO::getJobTracker()->registerJob(job);
        job->start();
    });
}

DownloadJob::DownloadJob(QWebEngineDownloadRequest *request, QObject *parent)
    : KJob(parent)
    , m_request(request)
{
    setCapabilities(KJob::Killable | KJob::Suspendable);
    const QString path = request->downloadDirectory() + QLatin1Char('/') + request->downloadFileName();
    setProperty("destUrl", QUrl::fromLocalFile(path));
    setProperty("immediateProgressReporting", true);

    connect(request, &QWebEngineDownloadRequest::totalBytesChanged, this, [this] {
        if (m_request && m_request->totalBytes() > 0) {
            setTotalAmount(KJob::Bytes, m_request->totalBytes());
        }
    });
    connect(request, &QWebEngineDownloadRequest::receivedBytesChanged, this, [this] {
        if (m_request) {
            setProcessedAmount(KJob::Bytes, m_request->receivedBytes());
        }
    });
    connect(request, &QWebEngineDownloadRequest::isFinishedChanged, this, &DownloadJob::onFinished);
    connect(request, &QObject::destroyed, this, [this] {
        if (!isFinished()) {
            setError(KJob::KilledJobError);
            emitResult();
        }
    });
}

void DownloadJob::start()
{
    const QString path = m_request->downloadDirectory() + QLatin1Char('/') + m_request->downloadFileName();
    Q_EMIT description(this,
                       i18nc("@title job", "Downloading"),
                       {i18nc("The source of a file operation", "Source"), m_request->url().toDisplayString()},
                       {i18nc("The destination of a file operation", "Destination"), path});
    if (m_request->totalBytes() > 0) {
        setTotalAmount(KJob::Bytes, m_request->totalBytes());
    }
    if (m_request->isFinished()) {
        onFinished();
    }
}

void DownloadJob::onFinished()
{
    if (!m_request || !m_request->isFinished() || isFinished()) {
        return;
    }
    switch (m_request->state()) {
    case QWebEngineDownloadRequest::DownloadCompleted:
        setProcessedAmount(KJob::Bytes, m_request->receivedBytes());
        break;
    case QWebEngineDownloadRequest::DownloadCancelled:
        setError(KJob::KilledJobError);
        break;
    default:
        setError(KJob::UserDefinedError);
        setErrorText(m_request->interruptReasonString());
        break;
    }
    // The profile keeps every request until it is deleted; free it now.
    m_request->deleteLater();
    emitResult();
}

bool DownloadJob::doKill()
{
    if (m_request) {
        m_request->cancel();
    }
    return true;
}

bool DownloadJob::doSuspend()
{
    if (m_request) {
        m_request->pause();
    }
    return true;
}

bool DownloadJob::doResume()
{
    if (m_request) {
        m_request->resume();
    }
    return true;
}
