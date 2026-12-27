// ****************************************************************************
//  sim-ftp.cpp                                                   DB48X project
// ****************************************************************************
//
//   File Description:
//
//     "Calculatrice" menu of the simulator: exchange of the /state, /config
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
#include "sim-dmcp.h"
#include "sim-window.h"
#include "sysmenu.h"
#include "user_interface.h"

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
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>


// Address of the board (board_cfg.h DBX_IP_ICS) and its FTP account
// (IP_FTP_SERVER_Start.c). The environment variable DB50X_FTP replaces the
// address, e.g. DB50X_FTP=usb.local
static const char FTP_HOST[]  = "192.168.137.2";
static const char FTP_LOGIN[] = "Admin:Secret";

static const char STATE_CFG[] = "state/state.cfg";

enum { CONNECT_S = 5, TRANSFER_S = 60, SAVE_MS = 5000, MAX_DEPTH = 8 };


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

    QMenu *menu = bar->addMenu("Calculatrice");
    menu->addAction("Tester la connexion", this, [this] { run(&FtpSync::testConnection); });
    menu->addSeparator();
    menu->addAction("Simulateur vers calculatrice (/state, /config)...",
                    this, [this] { run(&FtpSync::push); });
    menu->addAction("Calculatrice vers simulateur (/state, /data)...",
                    this, [this] { run(&FtpSync::pull); });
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

    QProgressDialog box("Connexion...", "Annuler", 0, 0, window);
    box.setWindowTitle("Calculatrice");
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
        QMessageBox::warning(window, "Calculatrice", error);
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
                   const QStringList &lines, bool question)
// ----------------------------------------------------------------------------
//   Show a list of files, true if the user accepts
// ----------------------------------------------------------------------------
{
    if (progress)
        progress->hide();

    QDialog      dialog(window);
    QVBoxLayout *layout = new QVBoxLayout(&dialog);
    dialog.setWindowTitle(title);
    QLabel *label = new QLabel(text);
    label->setWordWrap(true);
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
        buttons->addButton("Transférer", QDialogButtonBox::AcceptRole)
            ->setAutoDefault(false);
        QPushButton *no = buttons->addButton("Annuler",
                                             QDialogButtonBox::RejectRole);
        no->setDefault(true);
        no->setFocus();
    }
    else
    {
        buttons->addButton("Fermer", QDialogButtonBox::AcceptRole);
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
        message = "Transfert interrompu";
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
        return fail("Transfert interrompu");
    if (!wsl)
        return fail("curl ne démarre pas. Pour l'installer :\n\n"
                    "sudo apt install curl");
    return fail("WSL ne peut pas lancer curl.exe, le programme de Windows qui "
                "communique avec la calculatrice.\n\n"
                "Le fichier /etc/binfmt.d/WSLInterop.conf doit contenir :\n"
                ":WSLInterop:M::MZ::/init:PF\n\n"
                "Ensuite, tapez wsl --shutdown dans Windows et relancez WSL.");
}


int FtpSync::request(const QString &path, const QStringList &options,
                     const QByteArray &input, QByteArray &output)
// ----------------------------------------------------------------------------
//   One FTP request, returns the exit code of curl
// ----------------------------------------------------------------------------
{
    if (!findCurl())
        return -1;
    if (progress && progress->wasCanceled())
    {
        fail("Transfert interrompu");
        return -1;
    }

    QString     url  = "ftp://" + host + "/"
        + QString::fromLatin1(QUrl::toPercentEncoding(path, "/"));
    QStringList args = { "-q", "-sS", "--globoff", "--noproxy", "*",
                         "--connect-timeout", QString::number(CONNECT_S),
                         "--max-time", QString::number(TRANSFER_S),
                         "-u", FTP_LOGIN };
    QString     message;
    int         rc   = execute(curl, args + options + QStringList(url),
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
        why += "\n\nVérifiez que la calculatrice est branchée et allumée, et "
               "que FileZilla est fermé (deux connexions au plus).";
    else if (rc == 67)
        why += "\n\nLa calculatrice refuse l'utilisateur ou le mot de passe.";
    return fail(QString("Échec FTP sur /%1 (%2)\n\n%3")
                .arg(path, host, why));
}


bool FtpSync::list(const QString &dir, files_t &files, int depth)
// ----------------------------------------------------------------------------
//   Files of a directory of the calculator, with subdirectories if depth
// ----------------------------------------------------------------------------
//   A directory that does not exist has no file (CWD refused, curl error 9)
{
    // -rw-r--r--   1 root 1000 Jan  1  1980 DEFAULT.TXT (group optional)
    static const QRegularExpression entry(
        "^([-d])\\S+\\s+\\d+\\s+\\S+\\s+(?:\\S+\\s+)?(\\d+)\\s+"
        "[A-Za-z]{3}\\s+\\d+\\s+[\\d:]+\\s(.+)$");

    info("Lecture de /" + dir);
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
            return fail(QString("Réponse FTP inattendue pour /%1 :\n\n%2")
                        .arg(dir, line));
        QString name = match.captured(3);
        if (name.startsWith('.') || name.contains('/') || name.contains('\\'))
            continue;
        QString path = dir + "/" + name;
        if (match.captured(1) == "-")
            files[path] = match.captured(2).toLongLong();
        else if (depth > 0 && !list(path, files, depth - 1))
            return false;
    }
    return true;
}


bool FtpSync::download(const QString &path, qint64 size, QByteArray &data)
// ----------------------------------------------------------------------------
//   Read a file of the calculator, and check its size if it is known
// ----------------------------------------------------------------------------
{
    info("Réception de /" + path);
    int rc = request(path, {}, "", data);
    if (rc != 0)
        return requestFailed(path, rc);
    if (size >= 0 && data.size() != size)
        return fail(QString("/%1 : %2 octets reçus au lieu de %3")
                    .arg(path).arg(data.size()).arg(size));
    return true;
}


bool FtpSync::upload(const QString &path, const QByteArray &data)
// ----------------------------------------------------------------------------
//   Write a file on the calculator, then read it again to check it
// ----------------------------------------------------------------------------
{
    info("Envoi de /" + path);
    QByteArray output;
    int rc = request(path, { "--ftp-create-dirs", "-T", "-" }, data, output);
    if (rc != 0)
        return requestFailed(path, rc);
    if (!download(path, -1, output))
        return false;
    if (output != data)
        return fail(QString("/%1 : le fichier relu est différent").arg(path));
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
        return fail(QString("Écriture impossible : %1\n%2")
                    .arg(path, file.errorString()));
    return true;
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

    info("Enregistrement de l'état du simulateur");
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
    return fail("L'état du simulateur n'a pas pu être enregistré.\n\n"
                "Terminez le programme en cours, puis recommencez.");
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
        lines << QString("/%1  (%2 octets)").arg(it.key()).arg(it.value());
    show("Connexion réussie",
         QString("La calculatrice répond à l'adresse %1.\n"
                 "Contenu de /state : %2 fichier(s).")
         .arg(host).arg(lines.size()), lines, false);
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
                fail(QString("Ces deux fichiers n'en feraient qu'un sur la "
                             "calculatrice. Renommez ou supprimez l'un des "
                             "deux :\n\n%1\n%2").arg(names[i], names[j]));
                return;
            }

    QMap<QString, QByteArray> local;
    for (const QString &name : names)
        if (!readFile(name, local[name]))
        {
            fail("Lecture impossible : " + name);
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
        lines << (findName(there, it.key()).isEmpty() ? "nouveau   /"
                                                     : "remplacé  /") + it.key();
    if (!show("Simulateur vers calculatrice",
              "Ces fichiers vont être envoyés à la calculatrice. Ceux qu'ils "
              "remplacent seront d'abord copiés dans le dossier backup du "
              "simulateur. Les fichiers identiques ne sont pas récrits.",
              lines, true))
        return;

    // Everything is saved before the first write
    QString     backup = backupDir() + "/calculatrice/";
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
            error += QString("\n\n%1 fichier(s) envoyé(s) sur %2. Les anciens "
                             "sont dans :\n%3")
                .arg(sent.size()).arg(changed.size())
                .arg(QDir().absoluteFilePath(backup));
            return;
        }
        sent << "/" + name;
    }

    QString text = QString("%1 fichier(s) envoyé(s), %2 identique(s).")
        .arg(sent.size()).arg(same.size());
    if (QDir(backup).exists())
        text += "\nAnciens fichiers : " + QDir().absoluteFilePath(backup);
    if (current.isEmpty())
        text += "\n\nL'état courant du simulateur n'a pas de nom dans /state : "
                "le choix de l'état de la calculatrice n'a pas changé.";
    else
        text += QString("\n\nSur la calculatrice, faites maintenant \"%1\" "
                        "StLoad. Un StSave avant ce chargement remplacerait "
                        "l'état reçu.").arg(QFileInfo(current).completeBaseName());
    show("Transfert terminé", text, sent, false);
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
        fail("La calculatrice n'a aucun fichier dans /state et /data.");
        return;
    }

    QStringList here;
    localFiles("state", here);
    localFiles("data", here);
    QStringList lines;
    for (auto it = remote.cbegin(); it != remote.cend(); ++it)
        lines << (findName(here, it.key()).isEmpty() ? "nouveau   /"
                                                    : "remplacé  /") + it.key();
    if (!show("Calculatrice vers simulateur",
              "Avez-vous fait StSave sur la calculatrice ? Seul l'état "
              "enregistré est reçu.\n\n"
              "Ces fichiers vont être copiés dans le simulateur, qui "
              "rechargera ensuite son état. Ceux qu'ils remplacent seront "
              "d'abord copiés dans son dossier backup.", lines, true))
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
    info("Mise à jour du simulateur");
    stopCalculator();
    QString     backup = backupDir() + "/simulateur/";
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
                fail("Lecture impossible : " + name);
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

    QString text = QString("%1 fichier(s) reçu(s), %2 identique(s).")
        .arg(copied.size()).arg(same);
    if (QDir(backup).exists())
        text += "\nAnciens fichiers : " + QDir().absoluteFilePath(backup);
    if (!error.isEmpty())
    {
        error += "\n\n" + text;
        return;
    }
    if (current.isEmpty())
        text += "\n\nL'état choisi sur la calculatrice (state.cfg) n'a pas été "
                "trouvé : le simulateur a rechargé son état précédent, "
            + QString::fromUtf8(get_reset_state_file());
    else
        text += "\n\nÉtat chargé dans le simulateur : /" + current;
    show("Transfert terminé", text, copied, false);
}
