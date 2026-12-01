// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "diagnostics.h"

#include "messy-version.h"
#include "pagebridge.h"

#include <KLocalizedString>
#include <KMessageBox>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QTextStream>
#include <QPointer>
#include <QStandardPaths>
#include <QWebEnginePage>
#include <QWebEngineView>
#include <QWindow>

void Diagnostics::save(QWidget *window, QWebEngineView *view, PageBridge *bridge)
{
    QPointer<QWidget> guard(window);
    QWebEnginePage *page = view->page();

    QString qt;
    QTextStream out(&qt);
    const char *lifecycle[] = {"Active", "Frozen", "Discarded"};
    out << "Messy " << MESSY_VERSION_STRING << ", Qt " << qVersion() << ", platform " << QGuiApplication::platformName() << '\n'
        << "window: " << window->metaObject()->className() << " visible=" << window->isVisible() << " active=" << window->isActiveWindow()
        << " size=" << window->width() << 'x' << window->height() << " minimized=" << window->isMinimized() << '\n'
        << "view: visible=" << view->isVisible() << " size=" << view->width() << 'x' << view->height() << " geometry=" << view->geometry().x() << ','
        << view->geometry().y() << '\n'
        << "page: lifecycle=" << lifecycle[int(page->lifecycleState())] << " visible=" << page->isVisible()
        << " loading host=" << page->url().host() << " path=" << page->url().path().replace(QRegularExpression(QStringLiteral("\\d+")), QStringLiteral("#"))
        << " title-has-count=" << page->title().startsWith(QLatin1Char('(')) << '\n'
        << "bridge: inThread=" << bridge->inThread() << " details=" << bridge->detailsOpen() << '\n';

    bridge->diagnostics([guard, qt](const QString &pageReport) {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(dir);
        const QString path = dir + QStringLiteral("/diagnostics.txt");
        QFile f(path);
        // Append, so reports from several windows end up side by side.
        if (f.open(QIODevice::Append | QIODevice::Text)) {
            QTextStream s(&f);
            s << "==== " << QDateTime::currentDateTime().toString(Qt::ISODate) << " ====\n" << qt << "page report:\n" << pageReport << "\n\n";
        }
        if (guard) {
            KMessageBox::information(guard,
                                     xi18nc("@info",
                                            "A diagnostics report was added to <filename>%1</filename>.<nl/><nl/>"
                                            "It describes the page's layout (element types, sizes, visibility) and Messy's settings. "
                                            "It contains no message text, names or conversation ids.",
                                            path),
                                     i18nc("@title:window", "Diagnostics Report Saved"));
        }
    });
}
