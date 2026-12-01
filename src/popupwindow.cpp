// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#include "popupwindow.h"

#include "urlpolicy.h"
#include "webpage.h"
#include "webprofile.h"

#include <QGuiApplication>
#include <QTimer>
#include <QWebEngineFullScreenRequest>
#include <QVBoxLayout>
#include <QWebEngineView>

PopupWindow::PopupWindow(QWidget *parent)
    : QWidget(parent, Qt::Window)
    , m_view(new QWebEngineView(this))
    , m_page(new WebPage(m_view, true))
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowIcon(QGuiApplication::windowIcon());
    resize(960, 680);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_view);

    m_page->setBackgroundColor(palette().window().color());
    m_view->setPage(m_page);

    connect(m_page, &QWebEnginePage::titleChanged, this, &QWidget::setWindowTitle);
    connect(m_page, &QWebEnginePage::windowCloseRequested, this, &QWidget::close);
    connect(m_page, &WebPage::popupLeftApp, this, &QWidget::close);
    connect(m_page, &QWebEnginePage::urlChanged, this, [this](const QUrl &url) {
        if (!isVisible() && UrlPolicy::isInternalHost(url)) {
            show();
        }
    });
    connect(m_page, &QWebEnginePage::fullScreenRequested, this, [this](QWebEngineFullScreenRequest request) {
        request.toggleOn() ? showFullScreen() : showNormal();
        request.accept();
    });

    // A popup that never navigates anywhere useful should not linger in memory.
    QTimer::singleShot(std::chrono::seconds(20), this, [this] {
        if (!isVisible()) {
            close();
        }
    });
}

PopupWindow::~PopupWindow()
{
    // Calls run in popups: when one ends, the camera, microphone and screen
    // grants it used go too, so Facebook can't use them again unasked.
    WebProfile::forgetCapturePermissions(false);
}

WebPage *PopupWindow::page() const
{
    return m_page;
}
