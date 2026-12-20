cmake_minimum_required(VERSION 3.16)
project(SCJ_design02_1)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

set(CMAKE_PREFIX_PATH "D:/QT/6.11.1/mingw_64")

find_package(Qt6 COMPONENTS
        Core
        Gui
        Widgets
        Network
        REQUIRED)

set(MINIZ_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/miniz)

add_executable(SCJ_design02_1 WIN32
        main.cpp
        mainwindow.cpp
        mainwindow.h
        docxhandler.cpp
        docxhandler.h
        deepseekclient.cpp
        deepseekclient.h
        prompttemplates.cpp
        prompttemplates.h
        appstyle.cpp
        appstyle.h
        commentreviewdialog.cpp
        commentreviewdialog.h
        scoreviewdialog.cpp
        scoreviewdialog.h
        aiscore.h
        ${MINIZ_DIR}/miniz.c
        ${MINIZ_DIR}/miniz_tdef.c
        ${MINIZ_DIR}/miniz_tinfl.c
        ${MINIZ_DIR}/miniz_zip.c
)

target_include_directories(SCJ_design02_1 PRIVATE ${MINIZ_DIR})

target_link_libraries(SCJ_design02_1
        Qt::Core
        Qt::Gui
        Qt::Widgets
        Qt::Network
)

# Windows 原生 Schannel TLS 后端，支持 HTTPS（无需额外安装 OpenSSL）
qt_import_plugins(SCJ_design02_1
        INCLUDE_BY_TYPE tls
        Qt6::QSchannelBackendPlugin
)

if (WIN32)
    set(DEBUG_SUFFIX)
    if (MSVC AND CMAKE_BUILD_TYPE MATCHES "Debug")
        set(DEBUG_SUFFIX "d")
    endif ()

    set(QT_INSTALL_PATH "${CMAKE_PREFIX_PATH}")
    if (NOT EXISTS "${QT_INSTALL_PATH}/bin")
        set(QT_INSTALL_PATH "${QT_INSTALL_PATH}/..")
        if (NOT EXISTS "${QT_INSTALL_PATH}/bin")
            set(QT_INSTALL_PATH "${QT_INSTALL_PATH}/..")
        endif ()
    endif ()

    set(QT_BIN_DIR "${QT_INSTALL_PATH}/bin")
    set(QT_PLUGINS_DIR "${QT_INSTALL_PATH}/plugins")
    set(APP_OUTPUT_DIR "$<TARGET_FILE_DIR:${PROJECT_NAME}>")

    if (EXISTS "${QT_PLUGINS_DIR}/platforms/qwindows${DEBUG_SUFFIX}.dll")
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "${APP_OUTPUT_DIR}/plugins/platforms")
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${QT_PLUGINS_DIR}/platforms/qwindows${DEBUG_SUFFIX}.dll"
                "${APP_OUTPUT_DIR}/plugins/platforms/")
    endif ()

    if (EXISTS "${QT_PLUGINS_DIR}/tls/qschannelbackend.dll")
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "${APP_OUTPUT_DIR}/plugins/tls")
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${QT_PLUGINS_DIR}/tls/qschannelbackend.dll"
                "${APP_OUTPUT_DIR}/plugins/tls/")
    endif ()

    foreach (QT_LIB Core Gui Widgets Network)
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${QT_BIN_DIR}/Qt6${QT_LIB}${DEBUG_SUFFIX}.dll"
                "${APP_OUTPUT_DIR}")
    endforeach ()

    unset(WINDEPLOYQT_EXECUTABLE CACHE)
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${QT_BIN_DIR}")
    if (WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                --no-translations
                --no-system-d3d-compiler
                --no-opengl-sw
                "$<TARGET_FILE:${PROJECT_NAME}>"
                COMMENT "Deploying Qt runtime (including TLS plugins)...")
    endif ()
endif ()
