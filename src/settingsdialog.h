// SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <KConfigDialog>

class QCheckBox;

class SettingsDialog : public KConfigDialog
{
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget *parent);

    static const QString name;

protected:
    // "Start at login" lives in ~/.config/autostart, not in messyrc.
    void updateSettings() override;
    void updateWidgets() override;
    void updateWidgetsDefault() override;
    bool hasChanged() override;
    bool isDefault() override;

private:
    static QString autostartPath();
    static bool autostartEnabled();

    QCheckBox *m_autostart;
};
