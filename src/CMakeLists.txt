# SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
# SPDX-License-Identifier: GPL-3.0-or-later

configure_file(config-messy.h.in ${CMAKE_CURRENT_BINARY_DIR}/config-messy.h)

add_executable(messy)

target_sources(messy PRIVATE
    main.cpp
    about.cpp about.h
    mainwindow.cpp mainwindow.h
    webpage.cpp webpage.h
    webprofile.cpp webprofile.h
    notifier.cpp notifier.h
    trayicon.cpp trayicon.h
    downloads.cpp downloads.h
    popupwindow.cpp popupwindow.h
    settingsdialog.cpp settingsdialog.h
    urlpolicy.cpp urlpolicy.h
    sitelanguage.cpp sitelanguage.h
    pagebridge.cpp pagebridge.h
    pinnedchats.cpp pinnedchats.h
    trayart.cpp trayart.h
    chatwindow.cpp chatwindow.h
    chatdock.cpp chatdock.h
    contextmenu.cpp contextmenu.h
    diagnostics.cpp diagnostics.h
    messy.qrc
)

kconfig_add_kcfg_files(messy GENERATE_MOC messysettings.kcfgc)

target_include_directories(messy PRIVATE ${CMAKE_CURRENT_BINARY_DIR})

target_link_libraries(messy PRIVATE
    Qt6::Widgets
    Qt6::DBus
    Qt6::Network
    Qt6::WebEngineCore
    Qt6::WebEngineWidgets
    KF6::CoreAddons
    KF6::ConfigCore
    KF6::ConfigGui
    KF6::ConfigWidgets
    KF6::Crash
    KF6::DBusAddons
    KF6::GlobalAccel
    KF6::I18n
    KF6::KIOGui
    KF6::KIOWidgets
    KF6::Notifications
    KF6::NotifyConfig
    KF6::StatusNotifierItem
    KF6::WindowSystem
    KF6::XmlGui
    LayerShellQt::Interface
)

install(TARGETS messy ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(FILES messy.kcfg DESTINATION ${KDE_INSTALL_KCFGDIR})
install(FILES messy.notifyrc DESTINATION ${KDE_INSTALL_KNOTIFYRCDIR})
