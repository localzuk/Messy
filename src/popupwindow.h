// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QWidget>

class QWebEngineView;
class WebPage;

/// A window for pages Facebook opens with window.open(), mostly voice and video
/// calls. It shares the main profile (and so the session) and frees itself,
/// including its renderer, as soon as it is closed.
class PopupWindow : public QWidget
{
    Q_OBJECT
public:
    explicit PopupWindow(QWidget *parent = nullptr);
    ~PopupWindow() override;

    WebPage *page() const;

private:
    QWebEngineView *m_view;
    WebPage *m_page;
};
