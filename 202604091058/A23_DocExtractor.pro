QT       += core gui network sql xml widgets concurrent axcontainer webenginewidgets webchannel svg
CONFIG += c++17

# MSVC 下源文件为 UTF-8 时须指定 /utf-8，否则中文等字符会触发 C2001「常量中有换行符」等连锁错误
# 部分 Kit 的 CONFIG 不含 msvc 字样，多写几种条件提高命中率
msvc|win32-msvc* {
    QMAKE_CXXFLAGS += /utf-8
}
# Qt 6.5+：由 qmake 统一加 /utf-8（若版本不支持会忽略未知 CONFIG）
CONFIG += utf8_source

# 平台特定配置
win32 {
    # Windows 配置
    DEFINES += WIN32
    # MinGW：标题栏/边框 DWM 着色需链接 dwmapi（MSVC 使用源内 #pragma comment）
    win32-g++: LIBS += -ldwmapi
    INCLUDEPATH += $$PWD/zlib/include
    # 仅 MinGW 使用 -lz；MSVC 下先不链接 zlib，避免找不到 z.lib
    win32-g++ {
        LIBS += -lz
        LIBS += -L$$PWD/zlib/lib -lz
    }
}

macx {
    # Mac 配置
    CONFIG += app_bundle
    LIBS += -lz
}

# QXlsx 配置
QXLSX_DIR = $$PWD/QXlsx
INCLUDEPATH += $$QXLSX_DIR
DEFINES += XLSX_NO_LIB

# QXlsx 依赖 Qt 私有 ZIP 头；不同 Qt 版本/安装布局路径不一致
QT += core-private
INCLUDEPATH += \
    $$[QT_INSTALL_HEADERS]/QtCore/$$QT_VERSION/QtCore/private \
    $$[QT_INSTALL_HEADERS]/QtCore/$$QT_VERSION/QtCore \
    $$[QT_INSTALL_HEADERS]/QtCore/private

# 递归查找所有 .cpp 和 .h 文件
QXLSX_SOURCES = $$files($$QXLSX_DIR/*.cpp, true)
QXLSX_HEADERS = $$files($$QXLSX_DIR/*.h, true)

message("Found QXlsx sources: $$QXLSX_SOURCES")
message("Found QXlsx headers: $$QXLSX_HEADERS")

SOURCES += $$QXLSX_SOURCES
HEADERS += $$QXLSX_HEADERS        # 关键：让 moc 处理 QXlsx 的头文件

# 项目源文件
SOURCES += \
    main.cpp \
    mainwindow.cpp \
    webbridge.cpp \
    apiclient.cpp \
    database_manager.cpp \
    document_operator.cpp \
    table_filler.cpp \
    semantic_matcher.cpp \
    confidence_verifier.cpp \
    cross_validator.cpp \
    parallel_processor.cpp \
    cache_manager.cpp \
    local_model.cpp \
    word_editor.cpp \
    robustness_manager.cpp \
    document_fusion.cpp \
    smart_assistant.cpp \
    explainable_output.cpp \
    apiconfigdialog.cpp \
    guidedialog.cpp \
    logindialog.cpp \
    registerdialog.cpp

HEADERS += \
    mainwindow.h \
    webbridge.h \
    apiclient.h \
    database_manager.h \
    document_operator.h \
    table_filler.h \
    semantic_matcher.h \
    confidence_verifier.h \
    cross_validator.h \
    parallel_processor.h \
    cache_manager.h \
    local_model.h \
    word_editor.h \
    robustness_manager.h \
    document_fusion.h \
    smart_assistant.h \
    explainable_output.h \
    apiconfigdialog.h \
    guidedialog.h \
    logindialog.h \
    registerdialog.h

FORMS += mainwindow.ui \
    apiconfigdialog.ui \
    guidedialog.ui \
    logindialog.ui \
    registerdialog.ui

RESOURCES += resources.qrc

unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
