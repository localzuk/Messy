# SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.22)

project(messy VERSION 0.1.1 LANGUAGES CXX)

set(QT_MIN_VERSION "6.8.0")
set(KF_MIN_VERSION "6.5.0")

# Reverse-DNS application id. Change this if you publish under your own domain.
set(MESSY_APP_ID "io.github.messy.Messy" CACHE STRING "Reverse-DNS application id")

find_package(ECM ${KF_MIN_VERSION} REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMInstallIcons)
include(ECMSetupVersion)
include(FeatureSummary)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Core Gui Widgets DBus Network WebEngineCore WebEngineWidgets)
find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS
    CoreAddons
    Config
    ConfigWidgets
    Crash
    DBusAddons
    GlobalAccel
    I18n
    KIO
    Notifications
    NotifyConfig
    StatusNotifierItem
    WindowSystem
    XmlGui
)
find_package(LayerShellQt REQUIRED)

ecm_setup_version(${PROJECT_VERSION} VARIABLE_PREFIX MESSY VERSION_HEADER ${CMAKE_CURRENT_BINARY_DIR}/src/messy-version.h)

add_definitions(-DTRANSLATION_DOMAIN=\"messy\")

add_subdirectory(src)
add_subdirectory(icons)
add_subdirectory(data)

feature_summary(WHAT ALL INCLUDE_QUIET_PACKAGES FATAL_ON_MISSING_REQUIRED_PACKAGES)
