// ****************************************************************************
//  sim-window.cpp                                                DB48X project
// ****************************************************************************
//
//   File Description:
//
//     Main window for the DM42 simulator
//
//
//
//
//
//
//
// ****************************************************************************
//   (C) 2022 Christophe de Dinechin <christophe@dinechin.org>
//   This software is licensed under the terms outlined in LICENSE.txt
// ****************************************************************************
//   This file is part of DB48X.
//
//   DB48X is free software: you can redistribute it and/or modify
//   it under the terms outlined in the LICENSE.txt file
//
//   DB48X is distributed in the hope that it will be useful,
//   but WITHOUT ANY WARRANTY; without even the implied warranty of
//   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
// ****************************************************************************

#include "sim-window.h"

#include "dmcp.h"
#include "main.h"
#include "sim-eval.h"
#include "recorder.h"
#include "sim-dmcp.h"
#if DBX_FTP
#include "sim-ftp.h"
#include "sim-link.h"
#include <QMenuBar>
#endif // DBX_FTP
#include "symbol.h"
#include "sysmenu.h"
#include "target.h"
#include "tests.h"
#include "user_interface.h"

#if WASM
#include "emcc.h"
#else
#include "sim-rpl.h"
#include "ui_sim-window.h"
#include <iostream>
#include <QAudioFormat>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QAudioDevice>
#include <QAudioSink>
#include <QMediaDevices>
#else
#include <QAudioOutput>
#include <QAudioDeviceInfo>
#endif
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeyEvent>
#include <QMessageBox>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QtCore>
#include <QtGui>
#include <QtMath>



// ============================================================================
//
//   Java native interface for Android
//
// ============================================================================

#ifdef ANDROID
#include <QDir>
#include <QDirIterator>
#include <QSettings>
#include <QJniObject>
#include <atomic>
#include <jni.h>

void extract_android_assets();
static void android_haptic_tap();

extern "C"
// ----------------------------------------------------------------------------
//   Push a key from Java code
// ----------------------------------------------------------------------------
{
    JNIEXPORT void JNICALL
    Java_org_db48x_DB48xActivity_nativeKeyPush(JNIEnv *, jobject, jint key)
    {
        key_push(key);
    }

    JNIEXPORT void JNICALL
    Java_org_db50x_DB50xActivity_nativeKeyPush(JNIEnv *, jobject, jint key)
    {
        key_push(key);
    }
} // extern "C"

#endif // ANDROID
#endif // WASM


RECORDER(sim_window, 16, "Window management for the simulator");
RECORDER(sim_keys, 16, "Keys from the simulator");
RECORDER(sim_audio, 16, "Audio for the simulator");
RECORDER(sim_error, 16, "Errors in the simulator");

extern bool run_tests;
extern bool shift_held;
extern bool alt_held;

#if !WASM

MainWindow *MainWindow::mainWindow = nullptr;
qreal MainWindow::userScaling = 1.0;


MainWindow::MainWindow(QWidget *parent, bool console)
// ----------------------------------------------------------------------------
//    The main window of the simulator
// ----------------------------------------------------------------------------
    : QMainWindow(parent), ui(), rpl(this), tests(this), highlight(),
#if KBD_CASIO_50
      keyboard_width(1142), keyboard_height(1574), // sim/graph_75.png
#else // !KBD_CASIO_50
      keyboard_width(698), keyboard_height(878),
#endif // KBD_CASIO_50
      resizeDirection(0),
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
      devices(new QMediaDevices(this)),
#endif
      audio(), generator()
{
    mainWindow = this;

    QCoreApplication::setOrganizationName("DB48X");
    QCoreApplication::setApplicationName(PROGRAM_NAME);

    // Default the persisted state file path on first run, so that the RPL
    // engine's EXIT_PGM handler in main.cc actually writes a state file
    // (it's a no-op when no path has been configured). The file lives
    // under the app data dir; QDir::setCurrent() is already pointed there.
    // On Android, a file chosen in the file dialog has no .48S extension and
    // cannot be the state file: such a setting (written before
    // set_reset_state_file ignored it) is reset too.
    QString statePath = QSettings().value("state").toString();
    if (statePath.isEmpty()
#ifdef ANDROID
        || !statePath.endsWith(".48s", Qt::CaseInsensitive)
#endif // ANDROID
        )
    {
#if DBX_FILES
        // DBxxxx simulators: start from the demo state, as the calculators
        // do with state/state.cfg containing /state/Demo.48S
        QString defaultPath = QString("state/Demo.48S");
#else // !DBX_FILES
        QString defaultPath = QString("state/") + PROGRAM_NAME + ".48S";
#endif // DBX_FILES
        ui_save_setting("state", defaultPath.toUtf8().constData());
    }

    ui.setupUi(this);
#if DBX_FTP
    new FtpSync(this);          // Menu bar, deleted with the window
#endif // DBX_FTP

    // Disable automatic layout management for manual control
    QLayout *pageLayout = ui.stackedWidget->widget(0)->layout();
    if (pageLayout)
    {
        pageLayout->setParent(nullptr);
        delete pageLayout;
    }

    ui.centralWidget->layout()->setContentsMargins(0, 0, 0, 0);
    ui.centralWidget->layout()->setSpacing(0);

    ui.keyboard->setAttribute(Qt::WA_AcceptTouchEvents);
    ui.keyboard->installEventFilter(this);
#if DBX_FONTS
    aspectTimer.setSingleShot(true);
    connect(&aspectTimer, &QTimer::timeout, this, &MainWindow::fixAspect);
#endif // DBX_FONTS
    ui.screen->setAttribute(Qt::WA_AcceptTouchEvents);
    ui.screen->installEventFilter(this);
#if KBD_CASIO_50 == 1
    ui.keyboard->setStyleSheet(
        "border-image: url(:/bitmap/graph75.png) "
        "0 0 0 0 stretch stretch;");
#else
    ui.keyboard->setStyleSheet(
        "border-image: url(:/bitmap/keymap.png) "
        "0 0 0 0 stretch stretch;");
#endif
    highlight = new Highlight(ui.keyboard);
    highlight->setGeometry(0,0,0,0);
    highlight->show();

    setWindowTitle(PROGRAM_NAME);

    QObject::connect(this, SIGNAL(keyResizeSignal(const QRect &)),
                     highlight, SLOT(keyResizeSlot(const QRect &)));

#ifdef ANDROID
    // On Android, center the stacked widget within the central widget
    ui.centralWidget->setStyleSheet("background-color: black;");

    ui.stackedWidget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);

    // Set the layout to center its content horizontally
    QLayout *layout = ui.centralWidget->layout();
    if (layout)
        layout->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    layout = this->layout();
    if (layout)
        layout->setAlignment(Qt::AlignHCenter | Qt::AlignTop);

    adjustSize();

    QSize osz = size();
    QSize isz = ui.centralWidget->size();
    int x = (osz.width() - isz.width()) / 2;
    int y = (osz.height() - isz.height()) / 2;
    ui.centralWidget->move(x, y);

#else
    if (userScaling != 1.0)
    {
        QSize sz = size();
        resize(sz.width() * userScaling, sz.height() * userScaling);
    }
#endif

    // Audio setup
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    connect(devices, &QMediaDevices::audioOutputsChanged,
            this, &MainWindow::updateAudioDevices);
    initializeAudio(devices->defaultAudioOutput(), 0);
#else
    initializeAudio(QAudioDeviceInfo::defaultOutputDevice(), 0);
#endif

    setlocale(LC_ALL, "C");

    if (!console)
    {
#ifndef ANDROID
        // Restore last window geometry if we have one (must come before the
        // manual layout pass below, since we disabled automatic layout)
        QSettings settings;
        QByteArray savedGeometry =
            settings.value("MainWindow/geometry").toByteArray();
        if (!savedGeometry.isEmpty())
            restoreGeometry(savedGeometry);
#endif

        // Set initial geometry manually since we disabled layout management
        QResizeEvent initialResize(size(), size());
        resizeEvent(&initialResize);
    }
#ifdef ANDROID
    extract_android_assets();

    connect(qGuiApp, &QGuiApplication::applicationStateChanged,
            this, &MainWindow::handleAppStateChange);
#endif

    rpl.start();
    connect(&rpl, &QThread::finished, this, &MainWindow::onRplFinished);
    if (run_tests)
    {
        connect(&tests, &QThread::finished, this, &MainWindow::onTestsFinished);
        ui_ms_sleep(1000);      // In case we are loading a file
        tests.start();
    }

}


MainWindow::~MainWindow()
// ----------------------------------------------------------------------------
//  Destroy the main window
// ----------------------------------------------------------------------------
{
    if (tests.isRunning())
        tests.wait();
    if (rpl.isRunning())
    {
        key_push(tests::EXIT_PGM);
        rpl.wait();
    }
    record(sim_audio, "Deleting audio");
}


void MainWindow::onTestsFinished()
// ----------------------------------------------------------------------------
//   Tests completed: stop RPL and exit with pass/fail status
// ----------------------------------------------------------------------------
{
    pendingExitCode = tests.exitCode;
    requestShutdown();
}


void MainWindow::onRplFinished()
// ----------------------------------------------------------------------------
//   RPL thread ended: quit the Qt event loop
// ----------------------------------------------------------------------------
{
    QCoreApplication::exit(pendingExitCode);
}


void MainWindow::requestShutdown()
// ----------------------------------------------------------------------------
//   Ask the RPL thread to exit; quit immediately if it already stopped
// ----------------------------------------------------------------------------
{
    if (shutdownRequested)
        return;
    shutdownRequested = true;
    if (rpl.isRunning())
        key_push(tests::EXIT_PGM);
    else
        QCoreApplication::exit(pendingExitCode);
}


void MainWindow::closeEvent(QCloseEvent *event)
// ----------------------------------------------------------------------------
//  Persist window geometry across runs
// ----------------------------------------------------------------------------
{
    record(sim_window, "closeEvent");
#ifndef ANDROID
    QSettings settings;
    settings.setValue("MainWindow/geometry", saveGeometry());
#endif
    QMainWindow::closeEvent(event);
}


void MainWindow::resizeEvent(QResizeEvent * event)
// ----------------------------------------------------------------------------
//   Resizing the window
// ----------------------------------------------------------------------------
{
    // Compute size adjustment
    QSize  oldSize = event->oldSize();
    QSize  delta   = (oldSize.width() >= 0 && oldSize.height() >= 0)
                       ? event->size() - oldSize
                       : QSize(0, 0);
    int    dw      = delta.width();
    int    dh      = delta.height();

    // Compute new size
    QSize  newSize = size();
    QPoint newPos  = pos();
    int    nx      = newPos.x();
    int    ny      = newPos.y();
    int    nw      = newSize.width();
    int    nh      = newSize.height();
#if DBX_FTP
    nh -= menuBar()->sizeHint().height();       // The content is below
#endif // DBX_FTP

    record(sim_window,
           "Resize   x=%d y=%d w=%d h=%d dw=%d dh=%d",
           nx, ny, nw, nh, dw, dh);

#if DBX_FONTS
    // sim50*: no resize here, the window follows the mouse and the content
    // is scaled and centered; fixAspect() restores the proportions once,
    // 300 ms after the last change of size
    if (!aspectTimer.isActive())
        aspectStart = oldSize;
    if (!isMaximized() && !isFullScreen())
        aspectTimer.start(300);
#else // !DBX_FONTS
    // Preserve aspect ratio (420:800)
    const qreal r      = 420.0 / 800.0;
    bool        resize = false;
    if (nw > nh * r * 1.01)
    {
        if (!resizeDirection)
            resizeDirection = 2 - (dw > 0 || dh > 0);
        resize = true;
        record(sim_window, "Wide     x=%d y=%d w=%d h=%d dw=%d dh=%d",
               nx, ny, nw, nh, dw, dh);
    }
    else if (nw < nh * r * 0.99)
    {
        if (!resizeDirection)
            resizeDirection = 1 + (dh > 0 || dw > 0);
        resize = true;
        record(sim_window, "Narrow   x=%d y=%d w=%d h=%d dw=%d dh=%d",
               nx, ny, nw, nh, dw, dh);
    }

    if (resize && resizeDirection)
    {
        if (resizeDirection == 1)
            nh = nw / r;
        else if (resizeDirection == 2)
            nw = nh * r;
        record(sim_window, "Resizing dir=%d w=%d h=%d",
               resizeDirection, nw, nh);
#ifndef ANDROID
        QMainWindow::resize(nw, nh);
#endif
    }
#endif // DBX_FONTS

    int   sw = ui.screen->screen_width;
    int   sh = ui.screen->screen_height + 5;

#if DBX_FONTS
    // sim50*: the screen and the keyboard always fit in the window. When the
    // window is too wide for its height (fixAspect() not applied yet, or
    // undone by the window manager at a change of focus), both are narrower
    // and centered, instead of the keyboard drawn over the screen
    qreal fitw = nw;
    qreal hw   = qreal(sh) / sw + qreal(keyboard_height) / keyboard_width;
    if (nw * hw > nh)
        fitw = nh / hw;
    qreal sr       = fitw / sw;
    qreal scaledSW = fitw;
#else // !DBX_FONTS
    // Screen uses full window width
    qreal sr = qreal(nw) / sw;

    // Calculate scaled screen dimensions
    qreal scaledSW = nw;  // Full width
#endif // DBX_FONTS
    qreal scaledSH = sh * sr;

    // Remaining space for the keyboard
    qreal kh = nh - scaledSH;

    // Scale keyboard proportionally to fill remaining height
    qreal kr = kh / keyboard_height;
    qreal kw = keyboard_width * kr;

    // If keyboard is too wide, scale it down to window width
    if (kw > nw)
    {
        kr = qreal(nw) / keyboard_width;
        kw = nw;
        kh = keyboard_height * kr;
    }

    // Set screen ratio and geometry
    int xOffset      = (nw - scaledSW) / 2;
    int yOffset      = (nh - scaledSH - kh) / 2;
#ifdef ANDROID
    // The screen must also be at y=0. On Android, partial updates of a view
    // placed lower reach the display shifted down by twice its offset
    // instead of once, so its top rows (the header) are never refreshed
    // until something repaints the whole window. Leave the spare space
    // below the keyboard instead.
    yOffset = 0;
#endif
    int screenWidth  = scaledSW;
    int screenHeight = scaledSH;

#ifdef ANDROID
    // On Android: use a wider pixmap with black bars and position at x=0
    // This is because the primary screen needs to be at x=0, otherwise
    // we observe really weird refresh delays on the leftmost columns
    QScreen *screen = QGuiApplication::primaryScreen();
    if (screen)
    {
        QRect availableGeometry = screen->availableGeometry();
        int availableWidth = availableGeometry.width();
        xOffset = (availableWidth - nw) / 2;

        // Calculate where LCD content should be drawn within the pixmap
        int unscaledPixmapWidth = availableWidth / sr;
        int unscaledContentX = (xOffset + (nw - scaledSW) / 2) / sr;

        // Ensure pixmap is wide enough
        int requiredPixmapWidth = unscaledContentX + ui.screen->screen_width;
        if (unscaledPixmapWidth < requiredPixmapWidth)
            unscaledPixmapWidth = requiredPixmapWidth;

        // Set the pixmap to span the full width with black bars
        ui.screen->setPixmapGeometry(unscaledPixmapWidth, unscaledContentX);
        screenWidth = unscaledPixmapWidth * sr;
        xOffset = 0;
        nw = availableWidth;
    }
#endif // ANDROID

    // Position the screen view (always at 0,0 on Android)
    QRect sframe(xOffset, yOffset, screenWidth, screenHeight);
    ui.screen->setGeometry(sframe);
    ui.screen->setScale(sr);

    QRect kframe((nw - kw) / 2, yOffset + screenHeight, kw, kh);
    ui.keyboard->setGeometry(kframe);
}


#if DBX_FONTS
void MainWindow::fixAspect()
// ----------------------------------------------------------------------------
//   Resize once to the proportions of this variant (screen + keyboard)
// ----------------------------------------------------------------------------
//   Height / width of the window when the screen uses the full width and the
//   keyboard fills the rest, as laid out by resizeEvent(). The dimension that
//   changed the most since the start of the resize is kept.
{
    if (isMaximized() || isFullScreen())
        return;

    // Wayland (WSLg): the compositor owns the window size and sets it again at
    // each change of focus; a resize from here would only make the window
    // jump between two sizes. The layout of resizeEvent() fits the screen and
    // the keyboard in any window, with bars on the sides or below.
    if (QGuiApplication::platformName().startsWith("wayland"))
        return;

    qreal sw = ui.screen->screen_width;
    qreal sh = ui.screen->screen_height + 5;
    qreal hw = sh / sw + qreal(keyboard_height) / keyboard_width;

    int w = width();
    int h = height();
#if DBX_FTP
    const int bar = menuBar()->sizeHint().height();
    h -= bar;
#else // !DBX_FTP
    const int bar = 0;
#endif // DBX_FTP
    bool keepWidth = true;
    if (aspectStart.isValid())
        keepWidth = qAbs(w - aspectStart.width())
                 >= qAbs(h + bar - aspectStart.height());

    int nw = w;
    int nh = h;
    if (keepWidth)
        nh = qRound(w * hw);
    else
        nw = qRound(h / hw);

    record(sim_window, "Aspect   w=%d h=%d -> w=%d h=%d (keep %s)",
           w, h, nw, nh, keepWidth ? "width" : "height");
    if (qAbs(nw - w) > 1 || qAbs(nh - h) > 1)
        QMainWindow::resize(nw, nh + bar);
    aspectStart = QSize();
}
#endif // DBX_FONTS


#ifdef ANDROID
#include "sim-install.h"

void extract_android_assets()
// ----------------------------------------------------------------------------
//   On Android, the online help needs to be put in assets
// ----------------------------------------------------------------------------
{
    // On Android the AppDataLocation is completely inaccessible to the user.
    // Use GenericDataLocation so the user can access and handle the files.
    QString sandboxDir =
        QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    QDir().mkpath(sandboxDir);

    QSettings settings("DB48X", "Emulator");
    QString currentAssetVersion = DB48X_VERSION;
    QString savedAssetVersion = settings.value("AssetVersion", "").toString();

    if (savedAssetVersion != currentAssetVersion)
    {
        // The RPL engine opens its files with fopen(), so Qt resources are
        // invisible to it: they must exist as real files. Extract the whole
        // resource tree, not just the help. Without config/library.csv and
        // library/*.48s on disk, the only reachable library entries are the
        // ones compiled into basic_library[], i.e. Secrets and Physics.
        auto perms = QFileDevice::ReadOwner | QFileDevice::WriteOwner
            | QFileDevice::ReadUser;
        QDir from(":/");
        QDir to(sandboxDir);
        QDirIterator it(":/", QDirIterator::Subdirectories);
        while (it.hasNext())
        {
            QFileInfo fi(it.next());
            QString relPath = from.relativeFilePath(fi.absoluteFilePath());
            QString absPath = to.filePath(relPath);
            if (fi.isDir())
            {
                QDir().mkpath(absPath);
            }
            else if (fi.isFile())
            {
                QFileInfo targetInfo(absPath);
                QDir().mkpath(targetInfo.absolutePath());
                QFile::remove(absPath);
                sim_install_copy_file(fi.absoluteFilePath(), absPath,
                                      relPath, perms);
            }
        }

        sim_install_regenerate_help_indices(sandboxDir);


        settings.setValue("AssetVersion", currentAssetVersion);
    }

    QDir::setCurrent(sandboxDir);
}


static std::atomic<bool> is_dialog_open{false};

void MainWindow::handleAppStateChange(Qt::ApplicationState state)
// ----------------------------------------------------------------------------
//   Trigger background auto-save when Android suspends the app
// ----------------------------------------------------------------------------
{
    // If a native dialog is open, the user is actively managing state.
    // Abort the background auto-save to prevent recursive Intents.
    if (is_dialog_open)
        return;

    static bool isSaved = false;

    record(sim_window, "App state %d visible=%d active=%d",
           int(state), isVisible(), isActiveWindow());

    if (state == Qt::ApplicationActive)
    {
        isSaved = false;
        record(sim_window, "Foreground: show/raise/invalidate geometry=%dx%d",
               width(), height());

        // Mark every pixel as dirty so the RPL thread redraws everything.
        // Not on the first activation, at start: the layout is not final
        // yet, and the top rows of the stack would stay under the header.
        static bool started = false;
        if (started)
        {
            SimScreen::invalidate();
            key_push(0);
        }
        started = true;
    }
    else if ((state == Qt::ApplicationSuspended ||
              state == Qt::ApplicationHidden) &&
             !isSaved) // Check both suspend and hidden + avoid double save
    {
        record(sim_window, "Background: auto-save state=%d", int(state));
        // Ask the RPL thread to save the state when it is idle.
        // Saving from this thread while a program runs would read memory
        // that is changing, and write a broken or empty state file.
        sim_request_state_save();

        record(sim_window, "Android auto-save requested");
	isSaved = true;
    }
}
#endif

#if (KBD_CASIO_50 == 0)
    const int keyMap[] =
    // ----------------------------------------------------------------------------
    //   Key map for the DM42
    // ----------------------------------------------------------------------------
    {
        // Actual key mappings are in the relevant platform's target.h
        Qt::Key_Tab,        KB_ALPHA,
        Qt::Key_SysReq,     KB_ON,
        Qt::Key_Escape,     KB_ON,
        Qt::Key_Period,     KB_DOT,
        Qt::Key_Space,      KB_SPC,
        Qt::Key_Question,   KB_QUESTION,
        Qt::Key_Meta,       KB_SHIFT,

        Qt::Key_Plus,       KB_ADD,
        Qt::Key_Minus,      KB_SUB,
        Qt::Key_Asterisk,   KB_MUL,
        Qt::Key_Slash,      KB_DIV,

        Qt::Key_Enter,      KB_ENT,
        Qt::Key_Return,     KB_ENT,
        Qt::Key_Backspace,  KB_BKS,
        Qt::Key_Up,         KB_UP,
        Qt::Key_Down,       KB_DN,
        Qt::Key_Left,       KB_LF,
        Qt::Key_Right,      KB_RT,

        Qt::Key_F1,         KB_F1,
        Qt::Key_F2,         KB_F2,
        Qt::Key_F3,         KB_F3,
        Qt::Key_F4,         KB_F4,
        Qt::Key_F5,         KB_F5,
        Qt::Key_F6,         KB_F6,


        Qt::Key_F8,         KEY_SCREENSHOT,

        Qt::Key_0,          KB_0,
        Qt::Key_1,          KB_1,
        Qt::Key_2,          KB_2,
        Qt::Key_3,          KB_3,
        Qt::Key_4,          KB_4,
        Qt::Key_5,          KB_5,
        Qt::Key_6,          KB_6,
        Qt::Key_7,          KB_7,
        Qt::Key_8,          KB_8,
        Qt::Key_9,          KB_9,
        Qt::Key_A,          KB_A,
        Qt::Key_B,          KB_B,
        Qt::Key_C,          KB_C,
        Qt::Key_D,          KB_D,
        Qt::Key_E,          KB_E,
        Qt::Key_F,          KB_F,
        Qt::Key_G,          KB_G,
        Qt::Key_H,          KB_H,
        Qt::Key_I,          KB_I,
        Qt::Key_J,          KB_J,
        Qt::Key_K,          KB_K,
        Qt::Key_L,          KB_L,
        Qt::Key_M,          KB_M,
        Qt::Key_N,          KB_N,
        Qt::Key_O,          KB_O,
        Qt::Key_P,          KB_P,
        Qt::Key_Q,          KB_Q,
        Qt::Key_R,          KB_R,
        Qt::Key_S,          KB_S,
        Qt::Key_T,          KB_T,
        Qt::Key_U,          KB_U,
        Qt::Key_V,          KB_V,
        Qt::Key_W,          KB_W,
        Qt::Key_X,          KB_X,
        Qt::Key_Y,          KB_Y,
        Qt::Key_Z,          KB_Z,

    #ifdef KB_HOME
        Qt::Key_Home,       KB_HOME,
    #endif // KB_HOME

    #ifdef KB_HELP
        Qt::Key_F11,        KB_HELP,
    #endif // KB_HELP

#ifdef ANDROID
    Qt::Key_Back,       KB_BKS,
#endif // ANDROID


    0,0
};


    struct mousemap
    {
        int key, keynum;
        qreal left, right, top, bot;
    } mouseMap[] = {

    // Rectangles of the key caps as drawn in keyboard-db48x.png (698x878),
    // measured on the image. A press goes to the nearest cap, see findKey

    { Qt::Key_F1,         38, 0.047, 0.149, 0.040, 0.099 },
    { Qt::Key_F2,         39, 0.209, 0.311, 0.040, 0.099 },
    { Qt::Key_F3,         40, 0.371, 0.474, 0.040, 0.099 },
    { Qt::Key_F4,         41, 0.532, 0.635, 0.040, 0.099 },
    { Qt::Key_F5,         42, 0.692, 0.795, 0.040, 0.099 },
    { Qt::Key_F6,         43, 0.852, 0.956, 0.040, 0.099 },
        { Qt::Key_F1,        38, 0.01, 0.15, 0.03, 0.10 },
        { Qt::Key_F2,        39, 0.20, 0.32, 0.03, 0.10 },
        { Qt::Key_F3,        40, 0.345, 0.47, 0.03, 0.10 },
        { Qt::Key_F4,        41, 0.52, 0.63, 0.03, 0.10 },
        { Qt::Key_F5,        42, 0.68, 0.80, 0.03, 0.10 },
        { Qt::Key_F6,        43, 0.83, 0.95, 0.03, 0.10 },

    { Qt::Key_A,           1, 0.047, 0.149, 0.172, 0.222 },
    { Qt::Key_B,           2, 0.209, 0.311, 0.172, 0.222 },
    { Qt::Key_C,           3, 0.371, 0.474, 0.172, 0.222 },
    { Qt::Key_D,           4, 0.532, 0.635, 0.172, 0.222 },
    { Qt::Key_E,           5, 0.692, 0.795, 0.172, 0.222 },
    { Qt::Key_F,           6, 0.852, 0.956, 0.172, 0.222 },
        { Qt::Key_A,          1, 0.03, 0.15, 0.15, 0.22 },
        { Qt::Key_B,          2, 0.20, 0.32, 0.15, 0.22 },
        { Qt::Key_C,          3, 0.345, 0.47, 0.15, 0.22 },
        { Qt::Key_D,          4, 0.52, 0.63, 0.15, 0.22 },
        { Qt::Key_E,          5, 0.68, 0.80, 0.15, 0.22 },
        { Qt::Key_F,          6, 0.83, 0.95, 0.15, 0.22 },

    { Qt::Key_G,           7, 0.047, 0.149, 0.293, 0.345 },
    { Qt::Key_H,           8, 0.209, 0.311, 0.293, 0.345 },
    { Qt::Key_I,           9, 0.371, 0.474, 0.293, 0.345 },
    { Qt::Key_J,          10, 0.532, 0.635, 0.293, 0.345 },
    { Qt::Key_K,          11, 0.692, 0.795, 0.293, 0.345 },
    { Qt::Key_L,          12, 0.852, 0.956, 0.293, 0.345 },
        { Qt::Key_G,          7, 0.03, 0.15, 0.275, 0.345 },
        { Qt::Key_H,          8, 0.20, 0.32, 0.275, 0.345 },
        { Qt::Key_I,          9, 0.345, 0.47, 0.275, 0.345 },
        { Qt::Key_J,         10, 0.52, 0.63, 0.275, 0.345 },
        { Qt::Key_K,         11, 0.68, 0.80, 0.275, 0.345 },
        { Qt::Key_L,         12, 0.83, 0.95, 0.275, 0.345 },

    { Qt::Key_Return,     13, 0.047, 0.309, 0.410, 0.466 },
    { Qt::Key_M,          14, 0.370, 0.473, 0.410, 0.466 },
    { Qt::Key_N,          15, 0.532, 0.633, 0.410, 0.466 },
    { Qt::Key_O,          16, 0.692, 0.794, 0.410, 0.466 },
    { Qt::Key_Backspace,  17, 0.854, 0.956, 0.410, 0.466 },
        { Qt::Key_Return,    13, 0.03, 0.32, 0.40, 0.47 },
        { Qt::Key_M,         14, 0.345, 0.47, 0.40, 0.47 },
        { Qt::Key_N,         15, 0.51, 0.64, 0.40, 0.47 },
        { Qt::Key_O,         16, 0.68, 0.80, 0.40, 0.47 },
        { Qt::Key_Backspace, 17, 0.83, 0.95, 0.40, 0.47 },

    { Qt::Key_Up,         18, 0.047, 0.149, 0.534, 0.590 },
    { Qt::Key_7,          19, 0.242, 0.368, 0.534, 0.590 },
    { Qt::Key_8,          20, 0.438, 0.563, 0.534, 0.590 },
    { Qt::Key_9,          21, 0.635, 0.761, 0.534, 0.590 },
    { Qt::Key_Slash,      22, 0.834, 0.956, 0.534, 0.590 },
        { Qt::Key_Up,        18, 0.03, 0.15, 0.52, 0.59 },
        { Qt::Key_7,         19, 0.23, 0.36, 0.52, 0.59 },
        { Qt::Key_8,         20, 0.42, 0.56, 0.52, 0.59 },
        { Qt::Key_9,         21, 0.62, 0.75, 0.52, 0.59 },
        { Qt::Key_Slash,     22, 0.81, 0.95, 0.52, 0.59 },

    { Qt::Key_Down,       23, 0.047, 0.149, 0.656, 0.712 },
    { Qt::Key_4,          24, 0.242, 0.368, 0.656, 0.712 },
    { Qt::Key_5,          25, 0.438, 0.563, 0.656, 0.712 },
    { Qt::Key_6,          26, 0.635, 0.761, 0.656, 0.712 },
    { Qt::Key_Asterisk,   27, 0.834, 0.956, 0.656, 0.712 },
        { Qt::Key_Down,      23, 0.03, 0.15, 0.645, 0.715 },
        { Qt::Key_4,         24, 0.23, 0.36, 0.645, 0.715 },
        { Qt::Key_5,         25, 0.42, 0.56, 0.645, 0.715 },
        { Qt::Key_6,         26, 0.62, 0.75, 0.645, 0.715 },
        { Qt::Key_Asterisk,  27, 0.81, 0.95, 0.645, 0.715 },

    { Qt::Key_Alt,        28, 0.047, 0.149, 0.778, 0.835 },
    { Qt::Key_1,          29, 0.242, 0.368, 0.778, 0.835 },
    { Qt::Key_2,          30, 0.438, 0.563, 0.778, 0.835 },
    { Qt::Key_3,          31, 0.635, 0.761, 0.778, 0.835 },
    { Qt::Key_Minus,      32, 0.834, 0.956, 0.778, 0.835 },
        { Qt::Key_Alt,       28, 0.028, 0.145, 0.77, 0.84 },
        { Qt::Key_1,         29, 0.23, 0.36, 0.77, 0.84 },
        { Qt::Key_2,         30, 0.42, 0.56, 0.77, 0.84 },
        { Qt::Key_3,         31, 0.62, 0.75, 0.77, 0.84 },
        { Qt::Key_Minus,     32, 0.81, 0.95, 0.77, 0.84 },

    { Qt::Key_Escape,     33, 0.047, 0.149, 0.899, 0.957 },
    { Qt::Key_0,          34, 0.242, 0.368, 0.899, 0.957 },
    { Qt::Key_Period,     35, 0.438, 0.563, 0.899, 0.957 },
    { Qt::Key_Question,   36, 0.635, 0.761, 0.899, 0.957 },
    { Qt::Key_Plus,       37, 0.834, 0.956, 0.899, 0.957 },
        { Qt::Key_Escape,    33, 0.03, 0.15, 0.89, 0.97 },
        { Qt::Key_0,         34, 0.23, 0.36, 0.89, 0.97 },
        { Qt::Key_Period,    35, 0.42, 0.55, 0.89, 0.97 },
        { Qt::Key_Question,  36, 0.62, 0.74, 0.89, 0.97 },
        { Qt::Key_Plus,      37, 0.81, 0.95, 0.89, 0.97 },

    {                0,  0,      0.0,      0.0,      0.0,      0.0}
};




#ifdef ANDROID
static void android_haptic_tap()
// ----------------------------------------------------------------------------
//   Short vibration when a key is pressed, like the phone's own keyboard
// ----------------------------------------------------------------------------
//   View.performHapticFeedback needs no permission and honours the phone's
//   "vibrate on touch" setting. Like any call into the Android view system,
//   it must run on the Android main thread, not on Qt's.
{
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([]() {
        QJniObject activity(QNativeInterface::QAndroidApplication::context());
        if (!activity.isValid())
            return;
        QJniObject window =
            activity.callObjectMethod("getWindow", "()Landroid/view/Window;");
        if (!window.isValid())
            return;
        QJniObject decor =
            window.callObjectMethod("getDecorView", "()Landroid/view/View;");
        if (!decor.isValid())
            return;
        // performHapticFeedback leaves the strength to the phone, and on a
        // Galaxy S20 FE even VIRTUAL_KEY can barely be felt. Drive the
        // vibrator directly instead, with our own duration and amplitude
        // (needs the VIBRATE permission, granted at install time).
        // Driving the vibrator directly bypasses the phone's "touch feedback"
        // setting, so honour it by hand: no vibration when it is off
        QJniObject resolver = activity.callObjectMethod(
            "getContentResolver", "()Landroid/content/ContentResolver;");
        jint haptics = QJniObject::callStaticMethod<jint>(
            "android/provider/Settings$System", "getInt",
            "(Landroid/content/ContentResolver;Ljava/lang/String;I)I",
            resolver.object(),
            QJniObject::fromString("haptic_feedback_enabled").object<jstring>(),
            jint(1));
        static QJniObject vibrator;
        if (haptics && !vibrator.isValid())
            vibrator = activity.callObjectMethod(
                "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;",
                QJniObject::fromString("vibrator").object<jstring>());
        if (haptics && vibrator.isValid())
        {
            const jlong duration  = 20;  // ms
            const jint  amplitude = 255; // 1..255
            QJniObject effect = QJniObject::callStaticObjectMethod(
                "android/os/VibrationEffect", "createOneShot",
                "(JI)Landroid/os/VibrationEffect;", duration, amplitude);
            if (effect.isValid())
                vibrator.callMethod<void>("vibrate",
                                          "(Landroid/os/VibrationEffect;)V",
                                          effect.object());
        }
        // The standard key click, honouring the "touch sounds" setting. The
        // volume argument asks for full level instead of Android's default,
        // which is attenuated; the system volume still applies.
        QJniObject audio = activity.callObjectMethod(
            "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;",
            QJniObject::fromString("audio").object<jstring>());
        if (audio.isValid())
        {
            const jint FX_KEY_CLICK = 0;  // AudioManager.FX_KEY_CLICK
            audio.callMethod<void>("playSoundEffect", "(IF)V",
                                   FX_KEY_CLICK, jfloat(1.0f));
        }
    });
}
#endif // ANDROID
//        {                0,  0,      0.0,      0.0,      0.0,      0.0}
//    };

#endif


#if (KBD_CASIO_50 == 1)
    const int keyMap[] =
    // ----------------------------------------------------------------------------
    //   Key map for the Graph 75, using US international keyboard
    // ----------------------------------------------------------------------------
    {
        // Actual key mappings are in the relevant platform's target.h
        Qt::Key_F1,             KEY_F1,
        Qt::Key_F2,             KEY_F2,
        Qt::Key_F3,             KEY_F3,
        Qt::Key_F4,             KEY_F4,
        Qt::Key_F5,             KEY_F5,
        Qt::Key_F6,             KEY_F6,
        Qt::Key_F8,             KEY_SCREENSHOT,

        Qt::Key_Dead_Grave,     KEY_SHIFT,
        Qt::Key_BracketLeft,    KEY_STO,
        Qt::Key_BracketRight,   KEY_RCL,
        Qt::Key_Dead_Acute,     KEY_SHIFT2,
        Qt::Key_Left,           KEY_LEFT,
        Qt::Key_Up,             KEY_UP,

        Qt::Key_Tab,            KEY_ALPHA,
        Qt::Key_Equal,          KEY_SIGMA,
        Qt::Key_Backslash,      KEY_CAT,
        Qt::Key_Escape,         KEY_EXIT,
        Qt::Key_Down,           KEY_DOWN,
        Qt::Key_Right,          KEY_RIGHT,

        Qt::Key_A,          KB_A,
        Qt::Key_B,          KB_B,
        Qt::Key_C,          KB_C,
        Qt::Key_D,          KB_D,
        Qt::Key_E,          KB_E,
        Qt::Key_F,          KB_F,
        Qt::Key_G,          KB_G,
        Qt::Key_H,          KB_H,
        Qt::Key_I,          KB_I,
        Qt::Key_J,          KB_J,
        Qt::Key_K,          KB_K,
        Qt::Key_L,          KB_L,

        Qt::Key_M,          KB_M,
        Qt::Key_N,          KB_N,
        Qt::Key_O,          KB_O,
        Qt::Key_Backspace,  KEY_BSP,
        Qt::Key_Enter,      KEY_ENTER,
        Qt::Key_Return,     KEY_ENTER,

        Qt::Key_P,          KB_P,
        Qt::Key_Q,          KB_Q,
        Qt::Key_R,          KB_R,
        Qt::Key_S,          KB_S,
        Qt::Key_T,          KB_T,

        Qt::Key_U,          KB_U,
        Qt::Key_V,          KB_V,
        Qt::Key_W,          KB_W,
        Qt::Key_X,          KB_X,

        Qt::Key_Y,          KB_Y,
        Qt::Key_Z,          KB_Z,

        Qt::Key_7,          KB_7,
        Qt::Key_8,          KB_8,
        Qt::Key_9,          KB_9,

        Qt::Key_4,          KB_4,
        Qt::Key_5,          KB_5,
        Qt::Key_6,          KB_6,
        Qt::Key_Asterisk,   KEY_MUL,
        Qt::Key_Slash,      KEY_DIV,
 
        Qt::Key_1,          KB_1,
        Qt::Key_2,          KB_2,
        Qt::Key_3,          KB_3,
        Qt::Key_Plus,       KEY_ADD,
        Qt::Key_Minus,      KEY_SUB,
 
        Qt::Key_0,          KB_0,
        Qt::Key_Period,     KEY_DOT,
        Qt::Key_Comma,      KEY_E,
        Qt::Key_Semicolon,     KEY_CHS,
        Qt::Key_Space,      KEY_RUN,
        Qt::Key_Question,   KEY_RUN,





    #ifdef KB_HOME
        Qt::Key_Home,       KB_HOME,
    #endif // KB_HOME

    #ifdef KB_HELP
        Qt::Key_F11,        KB_HELP,
    #endif // KB_HELP

        0,0
    };

    struct mousemap
    {
        int key, keynum;
        qreal left, right, top, bot;
    } ;

struct mousemap mouseMap[]{
    // Mouse map for the Graph 75
    // Reference image: sim/graph_75.png, 1142 x 1574 pixels
    // Coordinates normalized between 0.0 and 1.0
    // Format:
    // { Qt::Key, CalculatorKey, x_min, x_max, y_min, y_max }

    // =========================================================
    // ROW A - FUNCTION KEYS
    // =========================================================

    { Qt::Key_F1,        K_A1, 0.066, 0.170, 0.024, 0.099 },
    { Qt::Key_F2,        K_A2, 0.221, 0.325, 0.024, 0.099 },
    { Qt::Key_F3,        K_A3, 0.376, 0.480, 0.024, 0.099 },
    { Qt::Key_F4,        K_A4, 0.531, 0.635, 0.024, 0.099 },
    { Qt::Key_F5,        K_A5, 0.686, 0.790, 0.024, 0.099 },
    { Qt::Key_F6,        K_A6, 0.841, 0.945, 0.024, 0.099 },


    // =========================================================
    // ROW B
    // =========================================================

    { Qt::Key_Alt,       K_B1, 0.049, 0.189, 0.142, 0.202 },
    { Qt::Key_G,         K_B2, 0.204, 0.344, 0.142, 0.202 },
    { Qt::Key_H,         K_B3, 0.359, 0.499, 0.142, 0.202 },
    { Qt::Key_F12,       K_B4, 0.514, 0.654, 0.142, 0.202 },

    // REPLAY - LEFT / UP

    { Qt::Key_Left,      K_B5, 0.675, 0.813, 0.180, 0.248 },
    { Qt::Key_Up,        K_B6, 0.768, 0.863, 0.112, 0.180 },


    // =========================================================
    // ROW C
    // =========================================================

    { Qt::Key_F15,       K_C1, 0.049, 0.189, 0.231, 0.292 },
    { Qt::Key_A,         K_C2, 0.204, 0.344, 0.231, 0.292 },
    { Qt::Key_F13,       K_C3, 0.359, 0.499, 0.231, 0.292 },
    { Qt::Key_Escape,    K_C4, 0.514, 0.654, 0.231, 0.292 },

    // REPLAY - DOWN / RIGHT

    { Qt::Key_Down,      K_C5, 0.768, 0.863, 0.248, 0.316 },
    { Qt::Key_Right,     K_C6, 0.818, 0.957, 0.180, 0.248 },


    // =========================================================
    // ROW D
    // =========================================================

    { Qt::Key_J,         K_D1, 0.049, 0.189, 0.340, 0.401 },
    { Qt::Key_K,         K_D2, 0.204, 0.344, 0.340, 0.401 },
    { Qt::Key_L,         K_D3, 0.359, 0.499, 0.340, 0.401 },
    { Qt::Key_C,         K_D4, 0.514, 0.654, 0.340, 0.401 },
    { Qt::Key_D,         K_D5, 0.669, 0.809, 0.340, 0.401 },
    { Qt::Key_B,         K_D6, 0.824, 0.964, 0.340, 0.401 },


    // =========================================================
    // ROW E
    // =========================================================

    { Qt::Key_F7,        K_E1, 0.049, 0.189, 0.430, 0.491 },
    { Qt::Key_F8,        K_E2, 0.204, 0.344, 0.430, 0.491 },
    { Qt::Key_F9,        K_E3, 0.359, 0.499, 0.430, 0.491 },
    { Qt::Key_I,         K_E4, 0.514, 0.654, 0.430, 0.491 },
    { Qt::Key_M,         K_E5, 0.669, 0.809, 0.430, 0.491 },
    { Qt::Key_F,         K_E6, 0.824, 0.964, 0.430, 0.491 },


    // =========================================================
    // ROW F
    // =========================================================

    { Qt::Key_7,         K_F1, 0.049, 0.213, 0.539, 0.623 },
    { Qt::Key_8,         K_F2, 0.236, 0.400, 0.539, 0.623 },
    { Qt::Key_9,         K_F3, 0.422, 0.586, 0.539, 0.623 },
    { Qt::Key_Backspace, K_F4, 0.608, 0.772, 0.539, 0.623 },
    { Qt::Key_Return,    K_F5, 0.795, 0.959, 0.539, 0.623 },


    // =========================================================
    // ROW G
    // =========================================================

    { Qt::Key_4,         K_G1, 0.049, 0.213, 0.651, 0.735 },
    { Qt::Key_5,         K_G2, 0.236, 0.400, 0.651, 0.735 },
    { Qt::Key_6,         K_G3, 0.422, 0.586, 0.651, 0.735 },
    { Qt::Key_Asterisk,  K_G4, 0.608, 0.772, 0.651, 0.735 },
    { Qt::Key_Slash,     K_G5, 0.795, 0.959, 0.651, 0.735 },


    // =========================================================
    // ROW H
    // =========================================================

    { Qt::Key_1,         K_H1, 0.049, 0.213, 0.764, 0.848 },
    { Qt::Key_2,         K_H2, 0.236, 0.400, 0.764, 0.848 },
    { Qt::Key_3,         K_H3, 0.422, 0.586, 0.764, 0.848 },
    { Qt::Key_Plus,      K_H4, 0.608, 0.772, 0.764, 0.848 },
    { Qt::Key_Minus,     K_H5, 0.795, 0.959, 0.764, 0.848 },


    // =========================================================
    // ROW I
    // =========================================================

    { Qt::Key_0,         K_I1, 0.049, 0.213, 0.876, 0.960 },
    { Qt::Key_Period,    K_I2, 0.236, 0.400, 0.876, 0.960 },
    { Qt::Key_O,         K_I3, 0.422, 0.586, 0.876, 0.960 },
    { Qt::Key_N,         K_I4, 0.608, 0.772, 0.876, 0.960 },
    { Qt::Key_Question,  K_I5, 0.795, 0.959, 0.876, 0.960 },


    { 0, 0, 0.0, 0.0, 0.0, 0.0 }
};

#endif

static mousemap *findKey(qreal relx, qreal rely, qreal w, qreal h)
// ----------------------------------------------------------------------------
//   Find the key cap nearest to a press, so that no gap is a dead zone
// ----------------------------------------------------------------------------
{
    mousemap *best = nullptr;
    qreal     bestDist = 0;
    for (mousemap *ptr = mouseMap; ptr->key; ptr++)
    {
        qreal dx = qMax(qMax(ptr->left - relx, relx - ptr->right), 0.0) * w;
        qreal dy = qMax(qMax(ptr->top - rely, rely - ptr->bot), 0.0) * h;
        qreal dist = dx * dx + dy * dy;
        if (!best || dist < bestDist)
        {
            best = ptr;
            bestDist = dist;
        }
    }
    return best;
}


void MainWindow::pushKey(int key)
// ----------------------------------------------------------------------------
//   When pushing a key, update the highlight rectangle
// ----------------------------------------------------------------------------
{
    QRect rect(0, 0, 0, 0);
    for (mousemap *ptr = mouseMap; ptr->key; ptr++)
    {
        if (ptr->keynum == key)
        {
            int w = ui.keyboard->width();
            int h = ui.keyboard->height();
            rect.setCoords(ptr->left * w, ptr->top * h,
                           ptr->right * w, ptr->bot * h);
            // Frame the cap rather than draw over its edge
            rect.adjust(-5, -5, 5, 5);
            break;
        }
    }
    record(sim_keys,
           "Key %d coords (%d, %d, %d, %d)",
           key,
           rect.x(),
           rect.y(),
           rect.width(),
           rect.height());
    emit keyResizeSignal(rect);
}


void Highlight::keyResizeSlot(const QRect &rect)
// ----------------------------------------------------------------------------
//   Receive signal that the widget was resized
// ----------------------------------------------------------------------------
{
    setGeometry(rect);
}


void Highlight::paintEvent(QPaintEvent *)
// ----------------------------------------------------------------------------
//   Repaing, showing the highlight
// ----------------------------------------------------------------------------
{
    QRect geo = geometry();
    record(sim_keys, "Repainting %d %d %d %d",
           geo.x(), geo.y(), geo.width(), geo.height());
    QRect local(3, 3, geo.width()-6, geo.height()-6);
    QPainter p(this);
    QPainterPath path;
    path.addRoundedRect(local, 8, 8);
    QPen pen(Qt::yellow, 4);
    p.setPen(pen);
    p.drawPath(path);
}


void MainWindow::keyPressEvent(QKeyEvent * ev)
// ----------------------------------------------------------------------------
//   Got a key - Push it to the simulator
// ----------------------------------------------------------------------------
{
    int  k   = ev->key();
    bool rep = ev->isAutoRepeat();
    record(sim_keys, "Key press %d%+s", k, rep ? " (autorepeat)" : "");

    if (rep)
    {
        ev->accept();
        return;
    }

    if (k == Qt::Key_F16)
        recorder_dump_for(tests::dump_on_fail);

    if (k == Qt::Key_F13 || k == Qt::Key_F14 || k == Qt::Key_F15 ||
        k == Qt::Key_F11 || k == Qt::Key_F12)
    {
        if (!tests.isRunning())
        {
            tests.onlyCurrent = k == Qt::Key_F11;
            tests.demo1 = k == Qt::Key_F13;
            tests.demo2 = k == Qt::Key_F14;
            tests.demo3 = k == Qt::Key_F15;
            tests.start();
        }
        else
        {
            tests.terminate();
            tests.wait();
            fprintf(stderr, "\n\n\nTests interrupted\n");
        }
    }
#if (KBD_CASIO_50 == 0)
    if (k == Qt::Key_F10)
    {
        static cstring keyboards[] =
        {
            "config/db48x.48k",
            "config/legacy.48k",
            "config/42style.48k",
            "config/true42.48k",
        };

        // Changing keymap while the calculator is running is not supported.
        extern user_interface ui;
        static uint newmap = 0;
        ui.load_keymap(keyboards[newmap++]);
        newmap %= sizeof(keyboards) / sizeof(keyboards[0]);
    }
#endif
    if (k == Qt::Key_F9)
    {
        const int header_h = 22;
        screenshot("screens/screenshot-", 0, header_h, LCD_W, LCD_H - header_h);
        ev->accept();
        return;
    }

    if (k == Qt::Key_F8)
    {
        key_push(tests::SAVE_PGM);
        return;
    }

    if (k == Qt::Key_C && (ev->modifiers() & Qt::ControlModifier))
    {
        QClipboard *clipboard = QApplication::clipboard();
        if (ev->modifiers() & Qt::ShiftModifier)
        {
            QPixmap &screen = MainWindow::theScreen();
            clipboard->setPixmap(screen);
        }
        else
        {
            char buf[4096];
            if (size_t sz = ui_clipboard_copy(buf, sizeof(buf)))
            {
                QByteArray ba(buf, sz);
                clipboard->setText(QString::fromUtf8(ba));
            }
        }
        ev->accept();
        return;
    }

    if (k == Qt::Key_V && (ev->modifiers() & Qt::ControlModifier))
    {
        QString text = QApplication::clipboard()->text();
        text.replace("\r\n", "\n");
        QByteArray ba = text.toUtf8();
        if (ba.size())
            ui_clipboard_paste(ba.constData(), ba.size());
        ev->accept();
        return;
    }

#if KBD_CASIO_50
    // The release of Shift or Alt is lost when another window takes the focus
    // (Alt+Tab): use the actual modifiers, else A enters "a", not [TRIG]
    if (k != Qt::Key_Shift && k != Qt::Key_Alt)
    {
        shift_held = ev->modifiers() & Qt::ShiftModifier;
        alt_held   = ev->modifiers() & Qt::AltModifier;
    }
#endif // KBD_CASIO_50

    if (k == Qt::Key_Shift)
    {
        shift_held = true;
    }
    else if (k == Qt::Key_Alt)
    {
        alt_held = true;
    }
    else if ((k >= Qt::Key_A && k <= Qt::Key_Z)    ||
             (k >= Qt::Key_F1 && k <= Qt::Key_F6))
    {
        if (shift_held)
            key_push(KEY_UP);
        else if (alt_held)
            key_push(KEY_DOWN);
    }

    for (int i = 0; keyMap[i] != 0; i += 2)
    {
        if (k == keyMap[i])
        {
            record(sim_keys, "Key %d found at %d, DM42 key is %d",
                   k, i, keyMap[i+1]);
            if (tests::running)
                tests::abort_requested = true;
            key_push(keyMap[i+1]);
            ev->accept();
            return;
        }
    }

    QMainWindow::keyPressEvent(ev);
}


void MainWindow::keyReleaseEvent(QKeyEvent * ev)
// ----------------------------------------------------------------------------
//   Released a key - Send a 0 to the simulator
// ----------------------------------------------------------------------------
{
    if (ev->isAutoRepeat())
    {
        ev->accept();
        return;
    }

    int k = ev->key();
    record(sim_keys, "Key release %d", k);
    if (k == Qt::Key_Shift)
        shift_held = false;
    else if (k == Qt::Key_Alt)
        alt_held = false;

    for (int i = 0; keyMap[i] != 0; i += 2)
    {
        if (k == keyMap[i])
        {
            record(sim_keys, "Key %d found at %d, sending key up", k, i);
            key_push(0);
            ev->accept();
            return;
        }
    }

    QMainWindow::keyReleaseEvent(ev);
}


bool MainWindow::eventFilter(QObject * obj, QEvent * ev)
// ----------------------------------------------------------------------------
//  Filter mouse / keyboard events
// ----------------------------------------------------------------------------
{
    if (ev->type() != QEvent::Resize &&
        ev->type() != QEvent::Move &&
        !QApplication::mouseButtons())
    {
        record(sim_window, "Clearing resize direction %d buttons %x",
               int(ev->type()),
               QApplication::mouseButtons());
        resizeDirection = 0;
    }

    if (obj == ui.keyboard)
    {
        record(sim_window, "Keyboard event type=%d", int(ev->type()));
        if ((ev->type() == QEvent::TouchBegin) ||
            (ev->type() == QEvent::TouchUpdate) ||
            (ev->type() == QEvent::TouchEnd) ||
            (ev->type() == QEvent::TouchCancel))
        {
            QTouchEvent *me = static_cast < QTouchEvent * >(ev);
#if QT_VERSION < 0x060000
            auto &touchPoints = me->touchPoints();
#else
            auto &touchPoints = me->points();
#endif // Qt version 6
            qsizetype npoints = touchPoints.count();

            record(sim_keys, "Touch event %d points", npoints);

            for(int k = 0; k < npoints; ++k) {
#if QT_VERSION < 0x060000
                QPointF coordinates = touchPoints.at(k).startPos();
#else
                QPointF coordinates = touchPoints.at(k).pressPosition();
#endif // Qt version 6
                qreal relx, rely;
                int   pressed;

                if(touchPoints.at(k).state() & Qt::TouchPointPressed)
                    pressed = 1;
                else if(touchPoints.at(k).
                        state() & Qt::TouchPointReleased)
                    pressed = 0;
                else
                    continue;   // NOT INTERESTED IN DRAGGING

                relx = coordinates.x() / (qreal) ui.keyboard->width();
                rely = coordinates.y() / (qreal) ui.keyboard->height();
                record(sim_keys, "  [%d] at (%f, %f) %+s",
                       k, relx, rely, pressed ? "pressed" : "released");

                if (!pressed)
                {
                    key_push(0);
                }
                else
                {
                    if (tests::running)
                        tests::abort_requested = true;
                    if (mousemap *ptr = findKey(relx, rely,
                                                ui.keyboard->width(),
                                                ui.keyboard->height()))
                    {
                        record(sim_keys, "  [%d] found at %d as %d",
                               k, ptr - mouseMap, ptr->keynum);
                        key_push(ptr->keynum);
#ifdef ANDROID
                        android_haptic_tap();
#endif
                    }
                }
            }

            return true;
        }

        if (ev->type() == QEvent::MouseButtonPress ||
            ev->type() == QEvent::MouseButtonDblClick)
        {
            QMouseEvent *me = static_cast < QMouseEvent * >(ev);
#if QT_VERSION < 0x060000
            qreal relx = (qreal) me->x() / (qreal) ui.keyboard->width();
            qreal rely = (qreal) me->y() / (qreal) ui.keyboard->height();
#else
            qreal relx =
                (qreal) me->position().x() / (qreal) ui.keyboard->width();
            qreal rely =
                (qreal) me->position().y() / (qreal) ui.keyboard->height();
#endif // Qt vertsion 6

            record(sim_keys, "Mouse button press at (%f, %f)", relx, rely);
            if (tests::running)
                tests::abort_requested = true;
            if (mousemap *ptr = findKey(relx, rely,
                                        ui.keyboard->width(),
                                        ui.keyboard->height()))
            {
                record(sim_keys, "Mouse coordinates found at %d as %d",
                       ptr - mouseMap, ptr->keynum);

                key_push(ptr->keynum);
#ifdef ANDROID
                android_haptic_tap();
#endif
            }

            return true;
        }

        if(ev->type() == QEvent::MouseButtonRelease)
        {
            record(sim_keys, "Mouse button released");
            key_push(0);
            return true;
        }

        return false;
    }

    return false;
}


bool MainWindow::screenshot(cstring basename, int x, int y, int w, int h)
// ----------------------------------------------------------------------------
//   Save a simulator screenshot under the "SCREEN" directory
// ----------------------------------------------------------------------------
{
    QString   name  = basename;
    QDateTime today = QDateTime::currentDateTime();
    name += today.toString("yyyyMMdd-hhmmss");
    name += ".png";
    return screensave(name.toUtf8().constData(), x, y, w, h);
}


bool MainWindow::screensave(cstring filename, int x, int y, int w, int h)
// ----------------------------------------------------------------------------
//   Save a simulator screenshot under the "SCREEN" directory
// ----------------------------------------------------------------------------
{
    QPixmap &screen = MainWindow::theScreen();
    QPixmap img = screen.copy(x, y, w, h);
    bool ok = img.save(filename, "PNG");
    record(sim_window,
           "Screen capture %+s for %s",
           ok ? "succeeded" : "failed",
           filename);
    return ok;
}


void MainWindow::load_keymap(cstring keymapfile)
// ----------------------------------------------------------------------------
//   A new keymap was loaded, update visible keyboard layout on screen
// ----------------------------------------------------------------------------
{
#if (KBD_CASIO_50 == 1)
    // Graph 75 keyboard is fixed: ignore keymap image changes.
    return;
#else
    QString path = QString::fromUtf8(keymapfile);
    auto apply = [path] {
        QFileInfo fi(path);
        QString name = fi.baseName() + ".png";
        QString style = ("border-image: url(:/bitmap/" + name + ") "
                         "0 0 0 0 stretch stretch;");
        theMainWindow()->ui.keyboard->setStyleSheet(style);
    };

    if (QThread::currentThread() == qApp->thread())
    {
        apply();
        return;
    }

    std::atomic<bool> done = false;
    postToThread([&] {
        apply();
        done = true;
    });
    while (!done)
        sys_delay(1);

#endif        
}



// ============================================================================
//
//   AudioGenerator: Generate audio output on demand
//
// ============================================================================

AudioGenerator::AudioGenerator(const QAudioFormat &format,
                               qint64              durationUs,
                               uint                freq)
// ----------------------------------------------------------------------------
//   Constructor for the audio generator
// ----------------------------------------------------------------------------
    : freq(freq)
{
    if (format.isValid())
        generateData(format, durationUs, freq);
}


void AudioGenerator::start()
// ----------------------------------------------------------------------------
//   Start generating samples
// ----------------------------------------------------------------------------
{
    open(QIODevice::ReadOnly);
}


void AudioGenerator::stop()
// ----------------------------------------------------------------------------
//   Stop generating samples
// ----------------------------------------------------------------------------
{
    pos = 0;
    close();
}


template <typename Data>
static inline void generate(char  *buffer,
                            size_t frames,
                            uint   channels,
                            uint   freq,
                            uint   sampleRate,
                            double scale,
                            double offset)
// ----------------------------------------------------------------------------
//  Generate data to a sample buffer
// ----------------------------------------------------------------------------
{
    Data  *ptr  = (Data *) buffer;
    double amp = 0.5;
    double rate = (2 * M_PI / 1000) * freq / sampleRate;
    scale *= amp;
    for (size_t f = 0; f < frames; f++)
    {
        double x = sin(rate * (f % sampleRate));
        // x *= sin(0.125 * rate * (f % sampleRate));
        x = x > 0 ? 1 : -1;
        x = x * scale + offset;
        Data sample = Data(x);
        for (uint c = 0; c < channels; c++)
            *ptr++ = sample;
    }
}


void AudioGenerator::generateData(const QAudioFormat &format,
                                  qint64              durationUs,
                                  uint                 freq)
// ----------------------------------------------------------------------------
//    Generating data for the samples
// ----------------------------------------------------------------------------
{
    uint   frameBytes   = format.bytesPerFrame();
    uint   channels     = format.channelCount();
    qint64 frames       = format.framesForDuration(durationUs);
    size_t bytes        = frames * frameBytes;
    int    sampleRate   = format.sampleRate();

    buffer.resize(bytes);
    char *start = buffer.data();

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    auto   sampleFormat = format.sampleFormat();
    switch (sampleFormat)
    {
    default:
    case QAudioFormat::UInt8:
        generate<quint8>(start, frames, channels, freq, sampleRate, 255./2, 255./2);
        break;
    case QAudioFormat::Int16:
        generate<qint16>(start, frames, channels, freq, sampleRate, 32767, 0);
        break;
    case QAudioFormat::Int32:
        generate<qint32>(start, frames, channels, freq, sampleRate,
                     std::numeric_limits<qint32>::max(), 0);
        break;
    case QAudioFormat::Float:
        generate<float>(start, frames, channels, freq, sampleRate, 1.0, 0.0);
        break;
    }
#else
    // Qt5 uses sampleSize() and sampleType() instead of sampleFormat()
    int sampleSize = format.sampleSize();
    QAudioFormat::SampleType sampleType = format.sampleType();

    if (sampleType == QAudioFormat::UnSignedInt && sampleSize == 8)
    {
        generate<quint8>(start, frames, channels, freq, sampleRate, 255./2, 255./2);
    }
    else if (sampleType == QAudioFormat::SignedInt && sampleSize == 16)
    {
        generate<qint16>(start, frames, channels, freq, sampleRate, 32767, 0);
    }
    else if (sampleType == QAudioFormat::SignedInt && sampleSize == 32)
    {
        generate<qint32>(start, frames, channels, freq, sampleRate,
                     std::numeric_limits<qint32>::max(), 0);
    }
    else if (sampleType == QAudioFormat::Float)
    {
        generate<float>(start, frames, channels, freq, sampleRate, 1.0, 0.0);
    }
    else
    {
        // Default fallback
        generate<qint16>(start, frames, channels, freq, sampleRate, 32767, 0);
    }
#endif
}


qint64 AudioGenerator::readData(char *data, qint64 len)
// ----------------------------------------------------------------------------
//   Read data from the buffer
// ----------------------------------------------------------------------------
{
    qint64 total = 0;
    if (!buffer.isEmpty())
    {
        while (len - total > 0)
        {
            qint64 chunk = qMin((buffer.size() - pos), len - total);
            memcpy(data + total, buffer.constData() + pos, chunk);
            pos = (pos + chunk) % buffer.size();
            total += chunk;
        }
    }
    return total;
}


qint64 AudioGenerator::writeData(const char *data, qint64 len)
// ----------------------------------------------------------------------------
//   We don't write data in our use case
// ----------------------------------------------------------------------------
{
    Q_UNUSED(data);
    Q_UNUSED(len);

    return 0;
}


qint64 AudioGenerator::bytesAvailable() const
// ----------------------------------------------------------------------------
//   Return number of bytes available in the generator
// ----------------------------------------------------------------------------
{
    return buffer.size() + QIODevice::bytesAvailable();
}


#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
void MainWindow::initializeAudio(const QAudioDevice &deviceInfo, uint freq)
#else
void MainWindow::initializeAudio(const QAudioDeviceInfo &deviceInfo, uint freq)
#endif
// ----------------------------------------------------------------------------
//   Audio setup for the simulator
// ----------------------------------------------------------------------------
{
    QAudioFormat format = deviceInfo.preferredFormat();
    const int    durationUs = 1000000 /* microseconds */;

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    audio.reset(new QAudioSink(deviceInfo, format));
#else
    audio.reset(new QAudioOutput(deviceInfo, format));
#endif
    generator.reset(new AudioGenerator(format, durationUs, freq));
    generator->start();
    audio->setVolume(0);
    audio->start(generator.data());
}


void MainWindow::startBuzzer(uint frequency)
// ----------------------------------------------------------------------------
//   Start a buzzer
// ----------------------------------------------------------------------------
{
    record(sim_audio, "Start buzzer %d.%02d Hz, creating samples",
           frequency / 100, frequency % 100);

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    initializeAudio(devices->defaultAudioOutput(), frequency);
#else
    initializeAudio(QAudioDeviceInfo::defaultOutputDevice(), frequency);
#endif
    audio->setVolume(1);
    switch (audio->state())
    {

    case QAudio::SuspendedState:
    case QAudio::StoppedState:
    case QAudio::IdleState:
        audio->resume();
        break;
    default:
    case QAudio::ActiveState:
        // no-op
        break;
    }
    playing = true;
}


void MainWindow::stopBuzzer()
// ----------------------------------------------------------------------------
//   Start a buzzer
// ----------------------------------------------------------------------------
{
    record(sim_audio, "Stop buzzer, audio state is %d", audio->state());
    switch (audio->state())
    {
    default:
    case QAudio::SuspendedState:
    case QAudio::StoppedState:
    case QAudio::IdleState:
        // No-op
        break;
    case QAudio::ActiveState:
        audio->suspend();
        break;
    }
    playing = false;
}


void MainWindow::updateAudioDevices()
// ----------------------------------------------------------------------------
//   Audio devices changed, restart without changing the frequency
// ----------------------------------------------------------------------------
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    initializeAudio(devices->defaultAudioOutput(), generator->frequency());
#else
    initializeAudio(QAudioDeviceInfo::defaultOutputDevice(), generator->frequency());
#endif
}



// ============================================================================
//
//   Interface with DMCP and the test harness
//
// ============================================================================

static bool forked_child = false;

void ui_forked()
// ----------------------------------------------------------------------------
//   Record that this process is a child forked by ParallelEval
// ----------------------------------------------------------------------------
//   Such a child has the RPL thread only: there is no thread left to draw
//   the screen, and a refresh would wait for it for a second each time.
{
    forked_child = true;
}


void ui_refresh()
// ----------------------------------------------------------------------------
//   Request a refresh of the LCD
// ----------------------------------------------------------------------------
{
    if (forked_child)
        return;

    static std::atomic<uint> refreshing = 0;
    uint count = 0;
    while (refreshing)
    {
        if (count++ > 1000)
        {
            record(sim_error, "Screen refresh did not occur after 1s");
            return;
        }
        sys_delay(1);
    }
    refreshing++;
    SimScreen::update_pixmap();
    postToThread([&] { SimScreen::refresh_lcd(); refreshing--; });
}


uint ui_refresh_count()
// ----------------------------------------------------------------------------
//   Return the number of times the display was actually udpated
// ----------------------------------------------------------------------------
{
    return SimScreen::redraw_count();
}


void ui_screenshot()
// ----------------------------------------------------------------------------
//   Take a screen snapshot
// ----------------------------------------------------------------------------
{
    MainWindow::screenshot();
}


void ui_push_key(int k)
// ----------------------------------------------------------------------------
//   Update display when pushing a key
// ----------------------------------------------------------------------------
{
    MainWindow::theMainWindow()->pushKey(k);
#if DBX_FTP
    BoardLink::keyPushed(k);    // Keyboard synchronization with the board
#endif // DBX_FTP
}


void ui_ms_sleep(uint ms_delay)
// ----------------------------------------------------------------------------
//   Suspend the current thread for the given interval in milliseconds
// ----------------------------------------------------------------------------
{
    QThread::msleep(ms_delay);
}


int ui_file_selector(const char *title,
                     const char *base_dir,
                     const char *ext,
                     file_sel_fn callback,
                     void       *data,
                     int         disp_new,
                     int         overwrite_check)
// ----------------------------------------------------------------------------
//  File selector function
// ----------------------------------------------------------------------------
{
#ifdef ANDROID
    // Engage the lock. If it was already true (e.g. touch bounce), safely abort.
    if (is_dialog_open.exchange(true)) {
        return MRET_EXIT;
    }
#endif

    QString path;
    bool done = false;

#ifdef ANDROID
    // Android SAF rejects absolute Linux paths like "/state".
    // We must use an empty string so the OS opens its default safe location.
    QString initial_dir = "";
    // Android requires a valid parent context to launch the intent.
    QWidget* parent_widget = MainWindow::theMainWindow();
#else
    QString initial_dir = base_dir;
    QWidget* parent_widget = nullptr;
#endif

    postToThread([&]{ // the functor captures parent and text by value
        path =
            disp_new
            ? QFileDialog::getSaveFileName(parent_widget,
                                           title,
                                           initial_dir,
                                           QString("*") + QString(ext),
                                           nullptr,
                                           overwrite_check
                                           ? QFileDialog::Options()
                                           : QFileDialog::DontConfirmOverwrite)
            : QFileDialog::getOpenFileName(parent_widget,
                                           title,
                                           initial_dir,
                                           QString("*") + QString(ext));
        std::cout << "Selected path: " << path.toStdString() << "\n";
        done = true;
    });

    while (!done)
        sys_delay(50);

    int ret = MRET_EXIT;
    if (!path.isNull())
    {
        QFileInfo fi(path);
        QString suffix = fi.suffix(); // On Linux we don't get the extension
        QString name = fi.fileName();
        path = fi.absoluteFilePath();
#ifdef ANDROID
        // Create a persistent, private sandbox path that standard C++ can read/write
        // This requires no permissions and survives app restarts.

        // On Android the AppDataLocation is completely inaccessible to the user.
        // In stead, use what is effectively equivalent to other platforms.
        // Allow the user to access and handle the files.
        QString sandboxDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        QDir().mkpath(sandboxDir); // Ensure the directory exists
        QString sandboxPath = sandboxDir + "/" + name;

        if (!disp_new)
        {
            // LOADING (Import): The user selected a file via the Android picker.
            // Use Qt to copy the Android URI data into our POSIX sandbox file.
            QFile::remove(sandboxPath);
            QFile::copy(path, sandboxPath);

            // Tell the DB48X engine to load from the sandbox.
            ret = callback(sandboxPath.toStdString().c_str(), name.toStdString().c_str(), data);
        }
        else
        {
            // SAVING (Export): Tell DB48X to save its state to the POSIX sandbox file.
            ret = callback(sandboxPath.toStdString().c_str(), name.toStdString().c_str(), data);

            // If the DB48X engine succeeded, use Qt to copy the sandbox file
            // out to the public Android URI the user selected.
            if (ret == MRET_EXIT) {
                QFile targetFile(path);
                if (targetFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                    QFile internalFile(sandboxPath);
                    if (internalFile.open(QIODevice::ReadOnly)) {
                        targetFile.write(internalFile.readAll());
                        internalFile.close();
                    }
                    targetFile.close();
                }
            }
        }
#else
        // --- Desktop Behavior ---
        if (QFileInfo("." + suffix) != QFileInfo(ext))
        {
            path += ext;
            name += ext;
        }
        QString here = QDir::currentPath() + QDir::separator();
        if (path.startsWith(here))
            path = path.remove(0, here.length());
        std::cout << "Got path: " << path.toStdString()
                  << ", name is " << name.toStdString() << "\n";
        ret = callback(path.toStdString().c_str(),
                       name.toStdString().c_str(),
                       data);
#endif
    }

#ifdef ANDROID
    is_dialog_open = false; // Release the lock
#endif

    return ret;
}


void ui_save_setting(const char *name, const char *value)
// ----------------------------------------------------------------------------
//  Save some settings
// ----------------------------------------------------------------------------
{
    QSettings settings;
    settings.setValue(name, value);
}


size_t ui_read_setting(const char *name, char *value, size_t maxlen)
// ----------------------------------------------------------------------------
//  Save some settings
// ----------------------------------------------------------------------------
{
    QSettings settings;
    QString current = settings.value(name).toString();
    if (current.isNull())
        return 0;
    if (value)
        strncpy(value, current.toStdString().c_str(), maxlen);
    return current.length();
}


uint last_battery_ms = 0;
uint battery = 1000;
bool charging = false;

uint ui_battery()
// ----------------------------------------------------------------------------
//   Return the battery voltage
// ----------------------------------------------------------------------------
{
    const uint vmax = 3000;
    const uint vmin = 2600;
    const uint vlow = (vmax + 3 * vmin) / 4;

    uint now = sys_current_ms();
    if (last_battery_ms < now - 1000)
        last_battery_ms = now - 1000;

    if (charging)
    {
        battery += (1000 - battery) * (now - last_battery_ms) / 6000;
        if (battery >= 990)
            charging = false;
    }
    else
    {
        battery -= (now - last_battery_ms) / 10;
        uint v = battery * (vmax - vmin) / 1000 + vmin;
        if (v < vlow)
            charging = true;
    }

    last_battery_ms = now;
    return battery;
}


bool ui_charging()
// ----------------------------------------------------------------------------
//   Return true if USB-powered or not
// ----------------------------------------------------------------------------
{
    return charging;
}


void ui_start_buzzer(uint frequency)
// ----------------------------------------------------------------------------
//   Start buzzer at given frequency
// ----------------------------------------------------------------------------
{
    if (forked_child)
        return;
    MainWindow *main = MainWindow::theMainWindow();
    if (main->buzzerPlaying())
        ui_stop_buzzer();

    postToThread([&] { main->startBuzzer(frequency); });

    while (!main->buzzerPlaying())
        sys_delay(20);
}


void ui_stop_buzzer()
// ----------------------------------------------------------------------------
//  Stop buzzer in simulator
// ----------------------------------------------------------------------------
{
    if (forked_child)
        return;
    MainWindow *main = MainWindow::theMainWindow();
    postToThread([&] { main->stopBuzzer(); });
    while (main->buzzerPlaying())
        sys_delay(20);
}


int ui_wrap_io(file_sel_fn callback, const char *path, void *data, bool)
// ----------------------------------------------------------------------------
//   Wrap I/Os into thread safety / file sync
// ----------------------------------------------------------------------------
{
    cstring name = path;
    for (cstring p = path; *p; p++)
        if (*p == '/' || *p == '\\')
            name = p + 1;
    return callback(path, name, data);
}

void ui_load_keymap(cstring name)
// ----------------------------------------------------------------------------
//   Change the visible keyboard layout
// ----------------------------------------------------------------------------
{
    MainWindow::load_keymap(name);
}


RECORDER(image_check,       16, "Comparison of images in Qt");
RECORDER(image_check_error, 16, "Error comparing images in Qt");
extern QDir testDirectory;

bool tests::image_match(cstring file, int x, int y, int w, int h, bool force)
// ----------------------------------------------------------------------------
//   Check if the screen matches a given file
// ----------------------------------------------------------------------------
{
    QPixmap &screen = MainWindow::theScreen();
    QPixmap img = screen.copy(x, y, w, h);
    QPixmap data;
    QString name = force ? "images/bad/" : "images/";
    name += file;
    name += ".png";
#ifdef CONFIG_COLOR
    name = "color-" + name;
#  endif // CONFIG_COLOR
    name = QDir(QString::fromUtf8(testing_path)).filePath(name);
    QFileInfo reference(name);
    if (force || !reference.exists() || !data.load(name, "PNG"))
    {
        bool result = img.save(name, "PNG");
        if (!result)
            record(image_check_error, "Can't save image: %s", strerror(errno));
        return result;
    }
    bool ok         = data.toImage() == img.toImage();
    uint mismatched = 0;
    if (!ok)
    {
        // Workaround for what appears to be a Qt bug, seen on Input test
        const auto &r = data.toImage();
        const auto &i = img.toImage();
        auto rw = r.width();
        auto rh = r.height();
        auto iw = i.width();
        auto ih = i.height();
        ok = true;
        if (rw != iw || rh != ih)
        {
            ok = false;
        }
        else
        {
            for (int x = 0; x < rw; x++)
            {
                for (int y = 0; y < rh; y++)
                {
                    QRgb rc = r.pixel(x, y);
                    QRgb ic = i.pixel(x, y);
                    if (rc != ic)
                        mismatched++;
                }
            }
            ok = mismatched < 5;
        }
        record(image_check, "%+s: %u mismatched", file, mismatched);
    }
    return ok;
}

#else // WASM

// ============================================================================
//
//   Platform support on WASM
//
// ============================================================================

static uint refresh_count = 0;

RECORDER(wasm, 16, "WASM interface");

void ui_refresh()
// ----------------------------------------------------------------------------
//   Request a refresh of the LCD
// ----------------------------------------------------------------------------
{
    refresh_count++;
    record(wasm, "Refresh count=%u", refresh_count);
    wasm_updated_screen = uintptr_t(lcd_buffer);
}


uint ui_refresh_count()
// ----------------------------------------------------------------------------
//   Return the number of times the display was actually udpated
// ----------------------------------------------------------------------------
{
    return refresh_count;
}


void ui_screenshot()
// ----------------------------------------------------------------------------
//   Take a screen snapshot
// ----------------------------------------------------------------------------
{

}


void ui_push_key(int k)
// ----------------------------------------------------------------------------
//   Update display when pushing a key
// ----------------------------------------------------------------------------
{
//    key_push(k);
}


void ui_ms_sleep(uint ms_delay)
// ----------------------------------------------------------------------------
//   Suspend the current thread for the given interval in milliseconds
// ----------------------------------------------------------------------------
{
#ifdef WASM
    emscripten_sleep(ms_delay);
#endif // WASM
}


int ui_file_selector(const char *title,
                     const char *base_dir,
                     const char *ext,
                     file_sel_fn callback,
                     void       *data,
                     int         disp_new,
                     int         overwrite_check)
// ----------------------------------------------------------------------------
//  File selector function
// ----------------------------------------------------------------------------
{
    return 0;
}



void ui_save_setting(const char *name, const char *value)
// ----------------------------------------------------------------------------
//  Save some settings
// ----------------------------------------------------------------------------
{
}


size_t ui_read_setting(const char *name, char *value, size_t maxlen)
// ----------------------------------------------------------------------------
//  Save some settings
// ----------------------------------------------------------------------------
{
    return 0;
}


uint last_battery_ms = 0;
uint battery = 1000;
bool charging = false;

uint ui_battery()
// ----------------------------------------------------------------------------
//   Return the battery voltage
// ----------------------------------------------------------------------------
{
    const uint vmax = 3000;
    const uint vmin = 2600;
    const uint vlow = (vmax + 3 * vmin) / 4;

    uint now = sys_current_ms();
    if (last_battery_ms < now - 1000)
        last_battery_ms = now - 1000;

    if (charging)
    {
        battery += (1000 - battery) * (now - last_battery_ms) / 6000;
        if (battery >= 990)
            charging = false;
    }
    else
    {
        battery -= (now - last_battery_ms) / 10;
        uint v = battery * (vmax - vmin) / 1000 + vmin;
        if (v < vlow)
            charging = true;
    }

    last_battery_ms = now;
    return battery;
}


bool ui_charging()
// ----------------------------------------------------------------------------
//   Return true if USB-powered or not
// ----------------------------------------------------------------------------
{
    return charging;
}


void ui_start_buzzer(uint frequency)
// ----------------------------------------------------------------------------
//   Start buzzer at given frequency
// ----------------------------------------------------------------------------
{
}


void ui_stop_buzzer()
// ----------------------------------------------------------------------------
//  Stop buzzer in simulator
// ----------------------------------------------------------------------------
{
}


int ui_wrap_io(file_sel_fn callback, const char *path, void *data, bool)
// ----------------------------------------------------------------------------
//   Wrap I/Os into thread safety / file sync
// ----------------------------------------------------------------------------
{
    cstring name = path;
    for (cstring p = path; *p; p++)
        if (*p == '/' || *p == '\\')
            name = p + 1;
    return callback(path, name, data);
}

void ui_load_keymap(cstring name)
// ----------------------------------------------------------------------------
//   Change the visible keyboard layout
// ----------------------------------------------------------------------------
{
}

#endif // WASM
