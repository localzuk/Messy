// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <KJob>

#include <QPointer>

class QWebEngineDownloadRequest;
class QWebEngineProfile;

namespace Downloads
{
/// Saves downloads (attachments, "Save image") straight to the Downloads
/// folder and reports them through Plasma's progress notifications, which
/// offer Open and Open Containing Folder when they finish.
void install(QWebEngineProfile *profile);
}

/// Wraps a QtWebEngine download as a KJob so Plasma can track, pause and cancel it.
class DownloadJob : public KJob
{
    Q_OBJECT
public:
    explicit DownloadJob(QWebEngineDownloadRequest *request, QObject *parent = nullptr);
    void start() override;

protected:
    bool doKill() override;
    bool doSuspend() override;
    bool doResume() override;

private:
    void onFinished();

    QPointer<QWebEngineDownloadRequest> m_request;
};
