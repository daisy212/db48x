#ifndef SIM_FTP_H
#define SIM_FTP_H
// ****************************************************************************
//  sim-ftp.h                                                     DB48X project
// ****************************************************************************
//
//   File Description:
//
//     "Calculatrice" menu of the simulator: exchange of files with a DBxxxx
//     board through its FTP server (DBX_FTP, sim50vga)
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

#include <QByteArray>
#include <QMap>
#include <QObject>
#include <QStringList>

class BoardLink;
class MainWindow;
class QAction;
class QProgressDialog;


class FtpSync : public QObject
// ----------------------------------------------------------------------------
//   The menu and its commands
// ----------------------------------------------------------------------------
{
public:
    FtpSync(MainWindow *window);

private:
    // Path without leading '/' -> size, sorted by path
    typedef QMap<QString, qint64> files_t;

    // Commands of the menu
    void run(void (FtpSync::*command)());
    void testConnection();
    void push();
    void pull();
    void initCalculator();
    void initSimulator();
    void synchronizeKeyboards(bool on);

    // Messages
    bool fail(const QString &message);
    void info(const QString &message);
    bool show(const QString &title, const QString &text,
              const QStringList &lines, const QString &accept = QString());

    // FTP requests
    int  execute(const QString &program, const QStringList &args,
                 const QByteArray &input, QByteArray &output, QString &message);
    bool findCurl();
    QString url(const QString &path);
    int  request(const QString &path, const QStringList &options,
                 const QByteArray &input, QByteArray &output);
    bool requestFailed(const QString &path, int rc);
    bool list(const QString &dir, files_t &files, int depth,
              QStringList *dirs = nullptr);
    bool download(const QString &path, qint64 size, QByteArray &data);
    bool upload(const QString &path, const QByteArray &data);
    bool uploadAll(const QString &root, const QStringList &names);
    bool remove(const QStringList &files, const QStringList &dirs);
    bool writeFile(const QString &path, const QByteArray &data);
    bool replaceFile(const QString &path, const QByteArray &data,
                     const QString &backup);

    // Calculator of the simulator
    void pause(int ms);
    bool saveState();
    void stopCalculator();
    void startCalculator();

private:
    MainWindow      *window;
    BoardLink       *link;
    QAction         *linkAction;
    QProgressDialog *progress = nullptr;
    bool             busy;
    QString          host;
    QString          curl;
    QString          error;
    QString          lastMessage;
};

#endif // SIM_FTP_H
