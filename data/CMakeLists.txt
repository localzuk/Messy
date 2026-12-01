# SPDX-FileCopyrightText: 2026 Tony Ayre <me@tonyayre.net>
# SPDX-License-Identifier: GPL-3.0-or-later

configure_file(messy.desktop.in ${CMAKE_CURRENT_BINARY_DIR}/${MESSY_APP_ID}.desktop @ONLY)
configure_file(messy.metainfo.xml.in ${CMAKE_CURRENT_BINARY_DIR}/${MESSY_APP_ID}.metainfo.xml @ONLY)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${MESSY_APP_ID}.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${MESSY_APP_ID}.metainfo.xml DESTINATION ${KDE_INSTALL_METAINFODIR})
