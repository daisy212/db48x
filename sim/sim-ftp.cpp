// ****************************************************************************
//  sim-ftp.cpp                                                   DB48X project
// ****************************************************************************
//
//   File Description:
//
//     "Calculator" menu of the simulator: exchange of the /state, /config
//     and /data files with a DBxxxx board, through its FTP server
//
//     The transfers are done by curl. Under WSL, this is the curl.exe of
//     Windows: with the Internet Connection Sharing that gives its address to
//     the board, WSL itself does not reach the 192.168.137.x network.
//     Data goes through stdin and stdout, so that no path has to be converted.
//
//
// ****************************************************************************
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

#include "sim-ftp.h"

#include "main.h"
#include "runtime.h"
#include "settings.h"
#include "sim-install.h"
#include "sim-link.h"
#include "sim-dmcp.h"
#include "sim-window.h"
#include "sysmenu.h"
#include "user_interface.h"

#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProgressDialog>
#include <QProxyStyle>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>


// Address of the board (board_cfg.h DBX_IP_ICS) and its FTP account
// (IP_FTP_SERVER_Start.c). The environment variable DB50X_FTP replaces the
// address, e.g. DB50X_FTP=usb.local
static const char FTP_HOST[]  = "192.168.137.2";
static const char FTP_LOGIN[] = "Admin:Secret";

static const char STATE_CFG[]  = "state/state.cfg";
static const char DEMO_STATE[] = "state/Demo.48S";

enum
{
    CONNECT_S  = 5,             // Timeouts
    TRANSFER_S = 60,
    SAVE_MS    = 5000,
    MAX_DEPTH  = 8,             // Subdirectories
    BATCH      = 32,            // Requests in one run of curl
};


class MenuBarStyle : public QProxyStyle
// ----------------------------------------------------------------------------
//   Alt is a key of the simulator: it must not move the focus to the menu bar
// ----------------------------------------------------------------------------
{
public:
    int styleHint(StyleHint hint, const QStyleOption *option,
                  const QWidget *widget, QStyleHintReturn *data) const override
    {
        if (hint == SH_MenuBar_AltKeyNavigation)
            return 0;
        return QProxyStyle::styleHint(hint, option, widget, data);
    }
};


FtpSync::FtpSync(MainWindow *window)
// ----------------------------------------------------------------------------
//   Create the menu
// ----------------------------------------------------------------------------
    : QObject(window), window(window), busy(false)
{
    host = qEnvironmentVariable("DB50X_FTP", FTP_HOST);

    QMenuBar *bar = window->menuBar();
    bar->setNativeMenuBar(false);
    QStyle *style = new MenuBarStyle;
    style->setParent(bar);
    bar->setStyle(style);

    QMenu *menu = bar->addMenu("Calculator");
    menu->addAction("Test connection",
                    this, [this] { run(&FtpSync::testConnection); });

    link       = new BoardLink(this);
    linkAction = menu->addAction("Synchronize keyboards");
    linkAction->setCheckable(true);
    connect(linkAction, &QAction::triggered,
            this, [this](bool on) { synchronizeKeyboards(on); });
    menu->addSeparator();
    menu->addAction("Simulator to calculator (/state, /config)...",
                    this, [this] { run(&FtpSync::push); });
    menu->addAction("Calculator to simulator (/state, /data)...",
                    this, [this] { run(&FtpSync::pull); });
    menu->addSeparator();
    menu->addAction("Init Calc (/config, /fonts, /help, /library, /state)...",
                    this, [this] { run(&FtpSync::initCalculator); });
    menu->addAction("Init Simulator (option -I, Demo state)...",
                    this, [this] { run(&FtpSync::initSimulator); });
}


void FtpSync::run(void (FtpSync::*command)())
// ----------------------------------------------------------------------------
//   Run one command of the menu, with a progress window over the simulator
// ----------------------------------------------------------------------------
{
    if (busy)
        return;
    busy = true;
    error.clear();
    curl.clear();

    QProgressDialog box("Connecting...", "Cancel", 0, 0, window);
    box.setWindowTitle("Calculator");
    box.setWindowModality(Qt::WindowModal);
    box.setMinimumDuration(0);
    box.setAutoReset(false);
    box.setAutoClose(false);
    box.show();
    progress = &box;
    (this->*command)();
    progress = nullptr;
    box.reset();

    if (!error.isEmpty())
        QMessageBox::warning(window, "Calculator", error);
    busy = false;
}


bool FtpSync::fail(const QString &message)
// ----------------------------------------------------------------------------
//   Record the first error, shown at the end of the command
// ----------------------------------------------------------------------------
{
    if (error.isEmpty())
        error = message;
    return false;
}


void FtpSync::info(const QString &message)
// ----------------------------------------------------------------------------
//   Show what is being done
// ----------------------------------------------------------------------------
{
    if (progress)
        progress->setLabelText(message);
}


bool FtpSync::show(const QString &title, const QString &text,
                   const QStringList &lines, const QString &accept)
// ----------------------------------------------------------------------------
//   Show a list of files, true if the user accepts
// ----------------------------------------------------------------------------
//   accept is the button that confirms, empty if there is nothing to confirm
{
    bool question = !accept.isEmpty();
    if (progress)
        progress->hide();

    QDialog      dialog(window);
    QVBoxLayout *layout = new QVBoxLayout(&dialog);
    dialog.setWindowTitle(title);
    QLabel *label = new QLabel(text);
    label->setWordWrap(true);
    label->setFixedWidth(440);
    layout->addWidget(label);
    if (!lines.isEmpty())
    {
        QPlainTextEdit *list = new QPlainTextEdit(lines.join('\n'));
        list->setReadOnly(true);
        layout->addWidget(list);
        dialog.resize(480, 400);
    }

    QDialogButtonBox *buttons = new QDialogButtonBox;
    if (question)
    {
        buttons->addButton(accept, QDialogButtonBox::AcceptRole)
            ->setAutoDefault(false);
        QPushButton *no = buttons->addButton("Cancel",
                                             QDialogButtonBox::RejectRole);
        no->setDefault(true);
        no->setFocus();
    }
    else
    {
        buttons->addButton("Close", QDialogButtonBox::AcceptRole);
    }
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    bool ok = dialog.exec() == QDialog::Accepted;
    if (progress && question && ok)
        progress->show();
    return ok;
}



// ============================================================================
//
//   FTP requests
//
// ============================================================================

int FtpSync::execute(const QString &program, const QStringList &args,
                     const QByteArray &input, QByteArray &output,
                     QString &message)
// ----------------------------------------------------------------------------
//   Run a program while the window stays alive, -1 if it did not complete
// ----------------------------------------------------------------------------
{
    QProcess   process;
    QEventLoop loop;
    connect(&process, &QProcess::finished, &loop, &QEventLoop::quit);
    connect(&process, &QProcess::errorOccurred, &loop, &QEventLoop::quit);
    if (progress)
        connect(progress, &QProgressDialog::canceled, &loop, &QEventLoop::quit);

    process.start(program, args);
    if (!process.waitForStarted())
    {
        message = process.errorString();
        return -1;
    }
    process.write(input);
    process.closeWriteChannel();
    if (process.state() != QProcess::NotRunning)
        loop.exec();
    if (process.state() != QProcess::NotRunning)
    {
        process.kill();
        process.waitForFinished();
        message = "Transfer interrupted";
        return -1;
    }
    output  = process.readAllStandardOutput();
    message = QString::fromUtf8(process.readAllStandardError()).trimmed();
    return process.exitStatus() == QProcess::NormalExit ? process.exitCode()
                                                        : -1;
}


bool FtpSync::findCurl()
// ----------------------------------------------------------------------------
//   Find a curl that can be run, the one of Windows under WSL
// ----------------------------------------------------------------------------
{
    if (!curl.isEmpty())
        return true;

    bool        wsl = qEnvironmentVariableIsSet("WSL_DISTRO_NAME");
    QStringList names;
    if (wsl)
        names << "curl.exe" << "/mnt/c/Windows/System32/curl.exe";
    else
        names << "curl";
    for (const QString &name : names)
    {
        QByteArray output;
        QString    message;
        if (execute(name, { "--version" }, "", output, message) == 0 &&
            output.startsWith("curl"))
        {
            curl = name;
            return true;
        }
    }
    if (progress && progress->wasCanceled())
        return fail("Transfer interrupted");
    if (!wsl)
        return fail("curl does not start. To install it:\n\n"
                    "sudo apt install curl");
    return fail("WSL cannot run curl.exe, the Windows program that talks to the "
                "calculator.\n\n"
                "The file /etc/binfmt.d/WSLInterop.conf must contain:\n"
                ":WSLInterop:M::MZ::/init:PF\n\n"
                "Then type wsl --shutdown in Windows and start WSL again.");
}


QString FtpSync::url(const QString &path)
// ----------------------------------------------------------------------------
//   Address of a file of the calculator
// ----------------------------------------------------------------------------
{
    return "ftp://" + host + "/"
        + QString::fromLatin1(QUrl::toPercentEncoding(path, "/"));
}


int FtpSync::request(const QString &path, const QStringList &options,
                     const QByteArray &input, QByteArray &output)
// ----------------------------------------------------------------------------
//   One FTP request, returns the exit code of curl
// ----------------------------------------------------------------------------
//   With an empty path, the addresses are in the options
{
    if (!findCurl())
        return -1;
    if (progress && progress->wasCanceled())
    {
        fail("Transfer interrupted");
        return -1;
    }

    QStringList args = { "-q", "-sS", "--globoff", "--noproxy", "*",
                         "--connect-timeout", QString::number(CONNECT_S),
                         "--max-time", QString::number(TRANSFER_S),
                         "-u", FTP_LOGIN };
    args += options;
    if (!path.isEmpty())
        args << url(path);
    QString     message;
    int         rc   = execute(curl, args,
                               input, output, message);
    lastMessage = message;
    return rc;
}


bool FtpSync::requestFailed(const QString &path, int rc)
// ----------------------------------------------------------------------------
//   Explain the failure of a request
// ----------------------------------------------------------------------------
{
    QString why = lastMessage;
    if (rc == 6 || rc == 7 || rc == 28)
        why += "\n\nCheck that the calculator is connected and switched on, "
               "and that FileZilla is closed (two connections at most).";
    else if (rc == 67)
        why += "\n\nThe calculator refuses the user name or the password.";
    return fail(QString("FTP failure on /%1 (%2)\n\n%3")
                .arg(path, host, why));
}


bool FtpSync::list(const QString &dir, files_t &files, int depth,
                   QStringList *dirs)
// ----------------------------------------------------------------------------
//   Files of a directory of the calculator, with subdirectories if depth
// ----------------------------------------------------------------------------
//   A directory that does not exist has no file (CWD refused, curl error 9)
{
    // -rw-r--r--   1 root 1000 Jan  1  1980 DEFAULT.TXT (group optional)
    static const QRegularExpression entry(
        "^([-d])\\S+\\s+\\d+\\s+\\S+\\s+(?:\\S+\\s+)?(\\d+)\\s+"
        "[A-Za-z]{3}\\s+\\d+\\s+[\\d:]+\\s(.+)$");

    info("Reading /" + dir);
    QByteArray output;
    int        rc = request(dir + "/", {}, "", output);
    if (rc == 9)
        return true;
    if (rc != 0)
        return requestFailed(dir, rc);

    const QStringList lines = QString::fromUtf8(output).split('\n');
    for (QString line : lines)
    {
        line.remove('\r');
        if (line.isEmpty() || line.startsWith("total "))
            continue;
        QRegularExpressionMatch match = entry.match(line);
        if (!match.hasMatch())
            return fail(QString("Unexpected FTP answer for /%1:\n\n%2")
                        .arg(dir, line));
        QString name = match.captured(3);
        if (name.startsWith('.') || name.contains('/') || name.contains('\\'))
            continue;
        QString path = dir + "/" + name;
        if (match.captured(1) == "-")
            files[path] = match.captured(2).toLongLong();
        else
        {
            if (dirs)
                *dirs << path;
            if (depth > 0 && !list(path, files, depth - 1, dirs))
                return false;
        }
    }
    return true;
}


bool FtpSync::download(const QString &path, qint64 size, QByteArray &data)
// ----------------------------------------------------------------------------
//   Read a file of the calculator, and check its size if it is known
// ----------------------------------------------------------------------------
{
    info("Receiving /" + path);
    int rc = request(path, {}, "", data);
    if (rc != 0)
        return requestFailed(path, rc);
    if (size >= 0 && data.size() != size)
        return fail(QString("/%1: %2 bytes received instead of %3")
                    .arg(path).arg(data.size()).arg(size));
    return true;
}


bool FtpSync::upload(const QString &path, const QByteArray &data)
// ----------------------------------------------------------------------------
//   Write a file on the calculator, then read it again to check it
// ----------------------------------------------------------------------------
{
    info("Sending /" + path);
    QByteArray output;
    int rc = request(path, { "--ftp-create-dirs", "-T", "-" }, data, output);
    if (rc != 0)
        return requestFailed(path, rc);
    if (!download(path, -1, output))
        return false;
    if (output != data)
        return fail(QString("/%1: the file read back is different").arg(path));
    return true;
}


static QByteArray curlQuote(QString text)
// ----------------------------------------------------------------------------
//   Quoted value in a curl configuration file
// ----------------------------------------------------------------------------
{
    text.replace("\\", "\\\\").replace("\"", "\\\"");
    return "\"" + text.toUtf8() + "\"\n";
}


bool FtpSync::uploadAll(const QString &root, const QStringList &names)
// ----------------------------------------------------------------------------
//   Write many files: several in each run of curl, much faster than upload()
// ----------------------------------------------------------------------------
//   Here curl opens the files itself: curl.exe needs their Windows path. The
//   caller checks the result and sends again what is missing with upload(),
//   so that an error is not fatal here, except when the connection is lost.
{
    if (!findCurl())
        return false;

    QString base = root + "/";
    if (curl.endsWith(".exe"))
    {
        QByteArray output;
        QString    message;
        if (execute("wslpath", { "-w", root }, "", output, message) != 0)
            return true;
        base = QString::fromUtf8(output).trimmed() + "\\";
    }

    for (int i = 0; i < names.size(); i += BATCH)
    {
        QByteArray        config;
        const QStringList batch = names.mid(i, BATCH);
        info(QString("Sending files: %1 / %2").arg(i).arg(names.size()));
        for (const QString &name : batch)
        {
            QString from = name;
            if (curl.endsWith(".exe"))
                from.replace('/', '\\');
            config += "upload-file = " + curlQuote(base + from);
            config += "url = " + curlQuote(url(name));
        }
        QByteArray output;
        int rc = request("", { "--fail-early", "--ftp-create-dirs",
                               "-K", "-" },
                         config, output);
        if (!error.isEmpty())
            return false;
        if (rc == 6 || rc == 7 || rc == 28 || rc == 67)
            return requestFailed(batch[0], rc);
    }
    return true;
}


bool FtpSync::remove(const QStringList &files, const QStringList &dirs)
// ----------------------------------------------------------------------------
//   Delete files, then directories, the deepest first
// ----------------------------------------------------------------------------
//   With '*', curl goes on when a command is refused: the caller lists the
//   directories again to check what remains. CWD has no '*': nothing is
//   deleted if the directory is not the right one.
{
    QStringList paths = files;
    for (int i = dirs.size() - 1; i >= 0; i--)
        paths << dirs[i];
    for (int i = 0; i < paths.size(); i += BATCH)
    {
        QByteArray config;
        QString    current;
        info(QString("Deleting: %1 / %2").arg(i).arg(paths.size()));
        for (int j = i; j < paths.size() && j < i + BATCH; j++)
        {
            QString dir = "/" + paths[j].section('/', 0, -2);
            if (dir != current)
                config += "quote = " + curlQuote("CWD " + dir);
            current = dir;
            config += "quote = "
                + curlQuote((j < files.size() ? "*DELE " : "*RMD ")
                            + paths[j].section('/', -1));
        }
        config += "url = " + curlQuote(url(""));
        QByteArray output;
        int rc = request("", { "-K", "-" }, config, output);
        if (rc != 0)
            return requestFailed("", rc);
    }
    return true;
}



// ============================================================================
//
//   Files of the simulator (the current directory is its data folder)
//
// ============================================================================

static bool readFile(const QString &path, QByteArray &data)
// ----------------------------------------------------------------------------
//   Read a whole file
// ----------------------------------------------------------------------------
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    data = file.readAll();
    return file.error() == QFileDevice::NoError;
}


bool FtpSync::writeFile(const QString &path, const QByteArray &data)
// ----------------------------------------------------------------------------
//   Write a whole file, the previous one remains until the new is complete
// ----------------------------------------------------------------------------
{
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) ||
        file.write(data) != data.size() || !file.commit())
        return fail(QString("Cannot write %1\n%2")
                    .arg(path, file.errorString()));
    return true;
}


bool FtpSync::replaceFile(const QString &path, const QByteArray &data,
                          const QString &backup)
// ----------------------------------------------------------------------------
//   Write a file of the simulator, after a copy of the previous one
// ----------------------------------------------------------------------------
{
    QByteArray old;
    if (QFile::exists(path))
    {
        if (!readFile(path, old))
            return fail("Cannot read " + path);
        if (old == data)
            return true;
        if (!writeFile(backup + path, old))
            return false;
    }
    return writeFile(path, data);
}


static void localFiles(const QString &dir, QStringList &files)
// ----------------------------------------------------------------------------
//   Files of a directory of the simulator, with its subdirectories
// ----------------------------------------------------------------------------
{
    const QFileInfoList entries =
        QDir(dir).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot,
                                QDir::Name);
    for (const QFileInfo &entry : entries)
    {
        QString path = dir + "/" + entry.fileName();
        if (entry.isDir())
            localFiles(path, files);
        else if (!path.endsWith(".tmp"))
            files << path;
    }
}


static QString findName(const QStringList &names, const QString &name)
// ----------------------------------------------------------------------------
//   Same name in a list: the file system of the calculator ignores the case
// ----------------------------------------------------------------------------
{
    if (names.contains(name))
        return name;
    for (const QString &n : names)
        if (n.compare(name, Qt::CaseInsensitive) == 0)
            return n;
    return QString();
}


static QString backupDir()
// ----------------------------------------------------------------------------
//   Directory for the files replaced by one transfer
// ----------------------------------------------------------------------------
{
    return "backup/"
        + QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss");
}



// ============================================================================
//
//   Calculator of the simulator
//
// ============================================================================

void FtpSync::pause(int ms)
// ----------------------------------------------------------------------------
//   Wait while the window stays alive
// ----------------------------------------------------------------------------
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}


bool FtpSync::saveState()
// ----------------------------------------------------------------------------
//   Save the state of the simulator, as F8, and wait until it is written
// ----------------------------------------------------------------------------
//   The state file is replaced at the end of the save: its time changes.
//   Without a state name (after StClean), there is nothing to save to.
{
    QString path = QString::fromUtf8(get_reset_state_file());
    if (path.isEmpty())
        return true;

    info("Saving the state of the simulator");
    pause(20);                  // The time of a very recent save must differ
    QDateTime     before = QFileInfo(path).lastModified();
    QElapsedTimer timer;
    timer.start();
    key_push(tests::SAVE_PGM);
    while (timer.elapsed() < SAVE_MS)
    {
        pause(20);
        QFileInfo now(path);
        if (now.exists() && now.lastModified() != before)
            return true;
    }
    return fail("The state of the simulator could not be saved.\n\n"
                "End the running program, then try again.");
}


void FtpSync::stopCalculator()
// ----------------------------------------------------------------------------
//   End the RPL thread, which saves its state, without closing the window
// ----------------------------------------------------------------------------
{
    disconnect(&window->rpl, &QThread::finished,
               window, &MainWindow::onRplFinished);
    key_push(tests::EXIT_PGM);
    while (!window->rpl.isFinished())
        pause(20);
}


void FtpSync::startCalculator()
// ----------------------------------------------------------------------------
//   Start the RPL thread again: it loads the state file and the keymap
// ----------------------------------------------------------------------------
{
    ::ui.clear_editor();
    rt.clear_error();
    rt.reset();
    Settings = settings();
    connect(&window->rpl, &QThread::finished,
            window, &MainWindow::onRplFinished);
    window->rpl.start();
}



// ============================================================================
//
//   Commands of the menu
//
// ============================================================================

void FtpSync::testConnection()
// ----------------------------------------------------------------------------
//   Show the content of /state on the calculator
// ----------------------------------------------------------------------------
{
    files_t files;
    if (!list("state", files, 0))
        return;
    QStringList lines;
    for (auto it = files.cbegin(); it != files.cend(); ++it)
        lines << QString("/%1  (%2 bytes)").arg(it.key()).arg(it.value());
    show("Connection OK",
         QString("The calculator answers at the address %1.\n"
                 "Content of /state: %2 file(s).")
         .arg(host).arg(lines.size()), lines);
}


void FtpSync::synchronizeKeyboards(bool on)
// ----------------------------------------------------------------------------
//   Each key of the simulator or of the calculator acts on both, or not
// ----------------------------------------------------------------------------
//   Only the keys are exchanged: both must start from the same state. The title
//   of the window shows the name of the calculator while the link works.
{
    QString title = window->windowTitle().section(" - keyboards: ", 0, 0);
    if (!on)
    {
        link->close();
        window->setWindowTitle(title);
        return;
    }
    link->onOpened = [this, title](const QString &name)
    {
        window->setWindowTitle(title + " - keyboards: " + name);
    };
    link->onLost = [this, title](const QString &reason)
    {
        linkAction->setChecked(false);
        window->setWindowTitle(title);
        QMessageBox::warning(window, "Synchronize keyboards", reason);
    };
    window->setWindowTitle(title + " - keyboards: connecting...");
    link->open(host);
}


void FtpSync::push()
// ----------------------------------------------------------------------------
//   Copy /state and /config of the simulator to the calculator
// ----------------------------------------------------------------------------
//   state.cfg is the name of the current state. The simulator has it in its
//   settings, so the file is made here with the name used by the calculator.
{
    files_t remote;
    if (!list("state", remote, MAX_DEPTH) || !list("config", remote, MAX_DEPTH))
        return;
    if (!saveState())
        return;

    QStringList names;
    localFiles("state", names);
    localFiles("config", names);
    names.removeAll(STATE_CFG);

    // Names that differ only by their case are one file on the calculator
    for (int i = 0; i < names.size(); i++)
        for (int j = i + 1; j < names.size(); j++)
            if (names[i].compare(names[j], Qt::CaseInsensitive) == 0)
            {
                fail(QString("These two files would be only one on the "
                             "calculator. Rename or delete one of "
                             "them:\n\n%1\n%2").arg(names[i], names[j]));
                return;
            }

    QMap<QString, QByteArray> local;
    for (const QString &name : names)
        if (!readFile(name, local[name]))
        {
            fail("Cannot read " + name);
            return;
        }

    QString current = QString::fromUtf8(get_reset_state_file());
    if (current.startsWith("state/") && local.contains(current))
        local[STATE_CFG] = "/" + current.toUtf8() + "\n";
    else
        current.clear();

    const QStringList there = remote.keys();
    QStringList       lines;
    for (auto it = local.cbegin(); it != local.cend(); ++it)
        lines << (findName(there, it.key()).isEmpty() ? "new        /"
                                                     : "replaced   /") + it.key();
    if (!show("Simulator to calculator",
              "These files will be sent to the calculator. The ones they replace "
              "are first copied to the backup folder of the simulator. "
              "Identical files are not written again.",
              lines, "Transfer"))
        return;

    // Everything is saved before the first write
    QString     backup = backupDir() + "/calculator/";
    QStringList changed, same;
    for (auto it = local.cbegin(); it != local.cend(); ++it)
    {
        QString name = findName(there, it.key());
        if (!name.isEmpty())
        {
            QByteArray old;
            if (!download(name, remote[name], old))
                return;
            if (old == it.value())
            {
                same << it.key();
                continue;
            }
            if (!writeFile(backup + name, old))
                return;
        }
        changed << it.key();
    }

    // state.cfg goes last, once the state it names is there
    if (changed.removeAll(STATE_CFG))
        changed << STATE_CFG;
    QStringList sent;
    for (const QString &name : changed)
    {
        QString target = findName(there, name);
        if (!upload(target.isEmpty() ? name : target, local[name]))
        {
            error += QString("\n\n%1 file(s) sent out of %2. The previous "
                             "ones are in:\n%3")
                .arg(sent.size()).arg(changed.size())
                .arg(QDir().absoluteFilePath(backup));
            return;
        }
        sent << "/" + name;
    }

    QString text = QString("%1 file(s) sent, %2 identical.")
        .arg(sent.size()).arg(same.size());
    if (QDir(backup).exists())
        text += "\nPrevious files: " + QDir().absoluteFilePath(backup);
    if (current.isEmpty())
        text += "\n\nThe current state of the simulator has no name in /state: "
                "the state selected on the calculator is unchanged.";
    else
        text += QString("\n\nOn the calculator, now do \"%1\" StLoad. "
                        "A StSave before that would replace the state "
                        "it received.").arg(QFileInfo(current).completeBaseName());
    show("Transfer done", text, sent);
}


void FtpSync::pull()
// ----------------------------------------------------------------------------
//   Copy /state and /data of the calculator to the simulator, and reload it
// ----------------------------------------------------------------------------
{
    files_t remote;
    if (!list("state", remote, MAX_DEPTH) || !list("data", remote, MAX_DEPTH))
        return;
    if (remote.isEmpty())
    {
        fail("The calculator has no file in /state and /data.");
        return;
    }

    QStringList here;
    localFiles("state", here);
    localFiles("data", here);
    QStringList lines;
    for (auto it = remote.cbegin(); it != remote.cend(); ++it)
        lines << (findName(here, it.key()).isEmpty() ? "new        /"
                                                    : "replaced   /") + it.key();
    if (!show("Calculator to simulator",
              "Did you do StSave on the calculator? Only the saved state is "
              "received.\n\n"
              "These files will be copied to the simulator, which then "
              "reloads its state. The ones they replace are first copied "
              "to its backup folder.", lines, "Transfer"))
        return;

    // Everything is received before the first change in the simulator
    QMap<QString, QByteArray> received;
    for (auto it = remote.cbegin(); it != remote.cend(); ++it)
        if (!download(it.key(), it.value(), received[it.key()]))
            return;
    if (!saveState())
        return;

    // The simulator is stopped while its files change, otherwise it would
    // save its previous state over the one that was received
    info("Updating the simulator");
    stopCalculator();
    QString     backup = backupDir() + "/simulator/";
    QStringList copied;
    int         same   = 0;
    here.clear();
    localFiles("state", here);
    localFiles("data", here);
    for (auto it = received.cbegin(); it != received.cend(); ++it)
    {
        QString name = findName(here, it.key());
        if (!name.isEmpty())
        {
            QByteArray old;
            if (!readFile(name, old))
            {
                fail("Cannot read " + name);
                break;
            }
            if (old == it.value())
            {
                same++;
                continue;
            }
            if (!writeFile(backup + name, old))
                break;
        }
        if (!writeFile(name.isEmpty() ? it.key() : name, it.value()))
            break;
        copied << "/" + it.key();
    }

    // The current state is the one of the calculator: "/state/St3.48S"
    QString    current;
    QByteArray cfg = received.value(findName(received.keys(), STATE_CFG));
    if (error.isEmpty() && !cfg.isEmpty())
    {
        int end = cfg.indexOf('\0');
        if (end >= 0)
            cfg.truncate(end);
        QString name = QString::fromUtf8(cfg).section('\n', 0, 0).trimmed();
        name.replace('\\', '/');
        while (name.startsWith('/'))
            name.remove(0, 1);
        here.clear();
        localFiles("state", here);
        current = findName(here, name);
        if (current.endsWith(".48s", Qt::CaseInsensitive))
            set_reset_state_file(current.toUtf8().constData());
        else
            current.clear();
    }
    startCalculator();

    QString text = QString("%1 file(s) received, %2 identical.")
        .arg(copied.size()).arg(same);
    if (QDir(backup).exists())
        text += "\nPrevious files: " + QDir().absoluteFilePath(backup);
    if (!error.isEmpty())
    {
        error += "\n\n" + text;
        return;
    }
    if (current.isEmpty())
        text += "\n\nThe state selected on the calculator (state.cfg) was not "
                "found: the simulator reloaded its previous state, "
            + QString::fromUtf8(get_reset_state_file());
    else
        text += "\n\nState loaded in the simulator: /" + current;
    show("Transfer done", text, copied);
}


void FtpSync::initCalculator()
// ----------------------------------------------------------------------------
//   Make /config, /fonts, /help and /library the same as in casio/
// ----------------------------------------------------------------------------
//   The files are written first, and those that are not in casio/ are deleted
//   at the end: if the transfer is cut, the calculator still has its fonts and
//   its help, and the command only has to be run again. The *.cfg files that
//   exist on the calculator are kept, except the choice of the 50-key keymap,
//   which always goes back to config/db50x.50k.
//   The state of casio/state/ and state.cfg, which selects it, are copied too.
//   The other states of the calculator are kept.
{
    static const char *const DIRS[] = { "config", "fonts", "help", "library", "state" };

    const QString root = DBX_CASIO_DIR;
    QStringList   names;
    {
        QStringList paths;
        for (const char *dir : DIRS)
        {
            int before = paths.size();
            localFiles(root + "/" + dir, paths);
            if (paths.size() == before)
            {
                fail(QString("No file in %1/%2\n\n"
                             "Run make db50x-casio.").arg(root, dir));
                return;
            }
        }
        for (const QString &path : paths)
            names << path.mid(root.size() + 1);
        names.removeAll(SIM_KEYMAP50_CFG);
        if (!names.contains(SIM_KEYMAP50))
        {
            fail(QString("%1/%2 is missing").arg(root, SIM_KEYMAP50));
            return;
        }
    }

    files_t     remote;
    QStringList remoteDirs;
    for (const char *dir : DIRS)
        if (!list(dir, remote, MAX_DEPTH, &remoteDirs))
            return;

    // The names of the calculator ignore the case
    QMap<QString, QString> source;      // lower case -> name in casio/
    QSet<QString>          sourceDirs;
    for (const QString &name : names)
    {
        source[name.toLower()] = name;
        for (QString dir = name.section('/', 0, -2); !dir.isEmpty();
             dir = dir.section('/', 0, -2))
            sourceDirs << dir.toLower();
    }
    QStringList extra, extraDirs, configs, kept;
    for (auto it = remote.cbegin(); it != remote.cend(); ++it)
    {
        const QString &name = it.key();
        if (name.compare(SIM_KEYMAP50_CFG, Qt::CaseInsensitive) == 0)
        {
            configs << name;
        }
        else if (name.startsWith("state/"))
        {
            if (source.contains(name.toLower()))
                configs << name;
        }
        else if (name.endsWith(".cfg", Qt::CaseInsensitive))
        {
            kept << name;
            names.removeAll(source.take(name.toLower()));
        }
        else if (!source.contains(name.toLower()))
            extra << name;
        else if (name.startsWith("config/"))
            configs << name;
    }
    for (const QString &dir : remoteDirs)
    {
        bool used = sourceDirs.contains(dir.toLower())
            || dir.startsWith("state/");
        for (const QString &name : kept)
            used = used || name.startsWith(dir + "/");
        if (!used)
            extraDirs << dir;
    }

    QStringList lines;
    for (const QString &name : extra)
        lines << "deleted    /" + name;
    for (const QString &dir : extraDirs)
        lines << "deleted    /" + dir + "/";
    for (const QString &name : kept)
        lines << "kept       /" + name;
    lines << "written    /" SIM_KEYMAP50_CFG "  (" SIM_KEYMAP50 ")";
    for (const QString &name : names)
        lines << "written    /" + name;
    if (!show("Init Calc",
              QString("/config, /fonts, /help and /library of the calculator "
                      "will be the same as in\n%1\n\n"
                      "%2 file(s) written, %3 deleted. The deleted files and "
                      "the modified files of /config and /state are first "
                      "copied to the backup folder of the simulator.\n\n"
                      "The state of casio/state is copied and selected by "
                      "state.cfg. The other states, /data and the other *.cfg "
                      "files are not changed, except keymap50.cfg, set to %4.")
              .arg(root).arg(names.size() + 1).arg(extra.size())
              .arg(SIM_KEYMAP50), lines, "Init Calc"))
        return;

    // Everything is saved before the first change
    QString backup = backupDir() + "/calculator/";
    for (const QString &name : configs + extra)
    {
        QByteArray old, data;
        if (!download(name, remote[name], old))
            return;
        if (name.compare(SIM_KEYMAP50_CFG, Qt::CaseInsensitive) == 0)
            data = SIM_KEYMAP50;
        else if (source.contains(name.toLower()))
            readFile(root + "/" + source[name.toLower()], data);
        if (!data.isEmpty() && data == old)
            continue;
        if (!writeFile(backup + name, old))
            return;
    }

    // Write, then send one by one the files that did not arrive
    const QString again = "\n\nThe calculator is only partly updated: "
        "run Init Calc again.";
    bool ok = uploadAll(root, names);
    if (ok)
    {
        remote.clear();
        for (const char *dir : DIRS)
            ok = ok && list(dir, remote, MAX_DEPTH);
    }
    if (ok)
    {
        QMap<QString, qint64> sizes;
        for (auto it = remote.cbegin(); it != remote.cend(); ++it)
            sizes[it.key().toLower()] = it.value();
        for (const QString &name : names)
        {
            QByteArray data;
            if (!readFile(root + "/" + name, data))
                ok = fail("Cannot read " + root + "/" + name);
            else if (sizes.value(name.toLower(), -1) != data.size())
                ok = upload(name, data);
            if (!ok)
                break;
        }
    }

    // The keymap is there: select it, then delete what is not in casio/
    if (ok)
        ok = upload(SIM_KEYMAP50_CFG, SIM_KEYMAP50);
    if (ok)
        ok = remove(extra, extraDirs);
    if (ok && !extra.isEmpty())
    {
        remote.clear();
        for (const char *dir : DIRS)
            ok = ok && list(dir, remote, MAX_DEPTH);
        for (const QString &name : extra)
            if (ok && remote.contains(name))
                ok = fail("The calculator refuses to delete /" + name);
    }
    if (!ok)
    {
        error += again;
        return;
    }

    QString text = QString("%1 file(s) written, %2 deleted, %3 *.cfg kept.")
        .arg(names.size() + 1).arg(extra.size()).arg(kept.size());
    if (QDir(backup).exists())
        text += "\nPrevious files: " + QDir().absoluteFilePath(backup);
    text += "\n\nRestart the calculator to load its new state, fonts and keymap. "
        "A StSave before that would replace the state it received.";
    show("Init Calc done", text, {});
}


void FtpSync::initSimulator()
// ----------------------------------------------------------------------------
//   Install the files of the simulator again, and start from the demo state
// ----------------------------------------------------------------------------
//   This is the option -I, plus the original demo state, which becomes the
//   current one as on the calculator after Init Calc. Files of config/ may have
//   been edited, and the demo state may have changed: they are saved first.
{
    if (!show("Init Simulator",
              "/config, /fonts, /help and /library of the simulator will be "
              "installed again, as with the option -I. The present /config is "
              "first copied to the backup folder.\n\n"
              "The simulator saves its current state, then starts from the "
              "original Demo state. A modified Demo state is first copied to "
              "the backup folder.\n\n"
              "/data, the other states and the other *.cfg files are "
              "not changed, except keymap50.cfg, set to " SIM_KEYMAP50 ".",
              {}, "Init Simulator"))
        return;
    if (!saveState())
        return;

    info("Updating the simulator");
    QString     backup = backupDir() + "/simulator/";
    QStringList configs;
    localFiles("config", configs);
    for (const QString &name : configs)
    {
        QByteArray data;
        if (!readFile(name, data))
        {
            fail("Cannot read " + name);
            return;
        }
        if (!writeFile(backup + name, data))
            return;
    }

    // The simulator saves its state when it stops, maybe in the demo state
    stopCalculator();
    sim_install_resources();
    QByteArray cfg = QByteArray("/") + DEMO_STATE;
    QByteArray demo;
    bool ok = readFile(QString(":/") + DEMO_STATE, demo)
        || fail(QString("Cannot read :/") + DEMO_STATE);
    ok = ok && replaceFile(DEMO_STATE, demo, backup)
        && replaceFile(STATE_CFG, cfg, backup);
    if (ok)
        set_reset_state_file(DEMO_STATE);
    startCalculator();
    if (ok)
        show("Init Simulator done",
             "The files of the simulator are installed, and the Demo state is "
             "loaded.\nPrevious files: " + QDir().absoluteFilePath(backup), {});
}
