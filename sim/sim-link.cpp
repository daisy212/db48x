// ****************************************************************************
//  sim-link.cpp                                                  DB48X project
// ****************************************************************************
//
//   File Description:
//
//     Link of the simulator with the TCP server of a DBxxxx board: the keys
//     of each side act on both. See the format of the messages in sim-link.h
//
//     Under WSL, the network of the board (192.168.137.x) can only be reached
//     by Windows programs. The TCP connection is made by PowerShell, which
//     copies its standard input to the board and the board to its output.
//     curl.exe is no use here: it does not send its input under WSL.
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

#include "sim-link.h"

#include "dmcp.h"
#include "target.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThread>


extern int key_remaining();                     // Free slots (sim/dmcp.cpp)

static const char PROTOCOL[] = "1 CASIO50 ";    // Start of the HELLO messages

enum
{
    PORT        = 4850,         // DBX_TCP_PORT of the board
    LAST_KEY    = K_A6,         // Codes above are commands of the simulator
    TICK_MS     = 1000,
    ROOM_MS     = 5,
    LOST_MS     = 5000,
    START_MS    = 15000,        // PowerShell can be slow to start
    STOP_MS     = 1000,
    MAX_HEADER  = 24,
    MAX_PAYLOAD = 16 << 20,
};

BoardLink *BoardLink::current = nullptr;


BoardLink::BoardLink(QObject *parent)
// ----------------------------------------------------------------------------
//   Prepare the link, closed
// ----------------------------------------------------------------------------
    : QObject(parent), boardHeld(0), active(false), greeted(false),
      injecting(false)
{
    current = this;
    connect(&relay, &QProcess::readyReadStandardOutput,
            this, [this] { receive(); });
    connect(&relay, &QProcess::finished, this, [this]
    {
        QString why = QString::fromLocal8Bit(relay.readAllStandardError());
        lost(greeted ? "The calculator closed the link."
             : "The calculator does not answer.\n\n" + why.trimmed());
    });
    connect(&relay, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError error)
    {
        if (error == QProcess::FailedToStart)
            lost("Cannot start " + relay.program() + "\n\n"
                 + relay.errorString());
    });
    connect(&pinger, &QTimer::timeout, this, [this] { tick(); });
    connect(&injector, &QTimer::timeout, this, [this] { injectKeys(); });
}


BoardLink::~BoardLink()
// ----------------------------------------------------------------------------
//   Close the link with the window
// ----------------------------------------------------------------------------
{
    boardHeld = 0;              // No key_push(): the window is being deleted
    close();
    current = nullptr;
}


void BoardLink::open(const QString &host)
// ----------------------------------------------------------------------------
//   Start the relay program. onOpened or onLost is called later
// ----------------------------------------------------------------------------
{
    close();
    input.clear();
    waiting.clear();
    held.clear();
    greeted = false;
    active  = true;
    heard.start();
    pinger.start(TICK_MS);

    // The name of the board goes in a command: no special character
    QString name = host.section(':', 0, 0);
    name.remove(QRegularExpression("[^A-Za-z0-9.-]"));

    if (!qEnvironmentVariableIsSet("WSL_DISTRO_NAME"))
    {
        relay.start("nc", { name, QString::number(PORT) });
        return;
    }

    // The relay ends when one side closes: the board, or this program. No
    // double quote here, the command line goes through WSL and Windows
    QString command = QString(
        "$ErrorActionPreference = 'Stop'; "
        "try { "
        "$c = New-Object Net.Sockets.TcpClient; "
        "$c.NoDelay = $true; "
        "if (-not $c.ConnectAsync('%1', %2).Wait(5000)) "
        "{ throw 'Connection timeout' }; "
        "$s = $c.GetStream(); "
        "$r = $s.CopyToAsync([Console]::OpenStandardOutput()); "
        "$w = [Console]::OpenStandardInput().CopyToAsync($s); "
        "[void][Threading.Tasks.Task]::WaitAny("
        "[Threading.Tasks.Task[]]@($r, $w)); "
        "[Environment]::Exit(0) "
        "} catch { "
        "[Console]::Error.WriteLine($_.Exception.GetBaseException().Message); "
        "[Environment]::Exit(2) }").arg(name).arg(int(PORT));
    QString program = "powershell.exe";
    if (QStandardPaths::findExecutable(program).isEmpty())
        program = "/mnt/c/Windows/System32/WindowsPowerShell/v1.0/"
            + program;
    relay.start(program, { "-NoProfile", "-Command", command });
}


void BoardLink::close()
// ----------------------------------------------------------------------------
//   Close the link: the relay ends when its input is closed
// ----------------------------------------------------------------------------
{
    active = false;
    pinger.stop();
    if (relay.state() != QProcess::NotRunning)
    {
        relay.closeWriteChannel();
        if (!relay.waitForFinished(STOP_MS))
        {
            relay.kill();
            relay.waitForFinished(STOP_MS);
        }
    }

    // A key held on the board would be repeated for ever
    waiting.clear();
    injector.stop();
    if (boardHeld)
        inject(0);
}


void BoardLink::lost(const QString &reason)
// ----------------------------------------------------------------------------
//   The link does not work any more
// ----------------------------------------------------------------------------
{
    if (!active)
        return;
    close();
    if (onLost)
        onLost(reason);
}


void BoardLink::tick()
// ----------------------------------------------------------------------------
//   Every second: tell the board that we are here, check that it is there
// ----------------------------------------------------------------------------
{
    if (heard.elapsed() > (greeted ? LOST_MS : START_MS))
        lost(greeted ? "The link with the calculator is lost."
             : "The calculator does not answer.");
    else if (greeted)
        send("PING");
}



// ============================================================================
//
//   Messages
//
// ============================================================================

void BoardLink::send(const QByteArray &type, const QByteArray &payload)
// ----------------------------------------------------------------------------
//   Send one message to the board
// ----------------------------------------------------------------------------
{
    relay.write(type + ' ' + QByteArray::number(payload.size()) + '\n'
                + payload);
}


void BoardLink::receive()
// ----------------------------------------------------------------------------
//   Cut the received bytes into messages
// ----------------------------------------------------------------------------
{
    input += relay.readAllStandardOutput();
    heard.restart();
    while (active)
    {
        int end = input.indexOf('\n');
        if (end < 0 && input.size() <= MAX_HEADER)
            return;
        bool       ok     = end >= 0 && end <= MAX_HEADER;
        QByteArray header = input.left(end);
        int        space  = header.indexOf(' ');
        int        size   = ok && space > 0 ? header.mid(space + 1).toInt(&ok)
                                            : -1;
        if (!ok || size < 0 || size > MAX_PAYLOAD)
        {
            lost("Unexpected answer from the calculator.");
            return;
        }
        if (input.size() < end + 1 + size)
            return;
        QByteArray payload = input.mid(end + 1, size);
        input.remove(0, end + 1 + size);
        message(header.left(space), payload);
    }
}


void BoardLink::message(const QByteArray &type, const QByteArray &payload)
// ----------------------------------------------------------------------------
//   Process one message of the board. Unknown types are ignored
// ----------------------------------------------------------------------------
{
    if (type == "HELLO")
    {
        if (!payload.startsWith(PROTOCOL))
        {
            lost("This calculator has another keyboard or another version of "
                 "the link:\n" + QString::fromUtf8(payload));
            return;
        }
        send("HELLO", QByteArray(PROTOCOL) + "simulator");
        greeted = true;
        if (onOpened)
            onOpened(QString::fromUtf8(payload.mid(sizeof(PROTOCOL) - 1)));
    }
    else if (type == "KEY" && greeted)
    {
        int key = payload.mid(1).toInt();
        if (key <= 0 || key > LAST_KEY)
            return;
        waiting << (payload[0] == 'P' ? key : 0);
        injectKeys();
    }
}



// ============================================================================
//
//   Keys
//
// ============================================================================

void BoardLink::keyPushed(int key)
// ----------------------------------------------------------------------------
//   A key goes to the calculator of the simulator: send it to the board too
// ----------------------------------------------------------------------------
//   Called by key_push(), also for the keys of the board and for the tests,
//   which are not sent. In the simulator, 0 releases all the keys.
{
    BoardLink *link = current;
    if (!link || QThread::currentThread() != link->thread() ||
        !link->greeted || !link->active || link->injecting)
        return;

    if (key == 0)
    {
        for (int k : link->held)
            link->send("KEY", "R" + QByteArray::number(k));
        link->held.clear();
    }
    else if (key > 0 && key <= LAST_KEY && key_remaining() > 0)
    {
        link->held << key;
        link->send("KEY", "P" + QByteArray::number(key));
    }
}


void BoardLink::injectKeys()
// ----------------------------------------------------------------------------
//   Give the keys of the board to the simulator, as long as there is room
// ----------------------------------------------------------------------------
//   The key buffer of the simulator is very short: the others wait
{
    while (!waiting.isEmpty() && key_remaining() > 0)
        inject(waiting.takeFirst());
    if (waiting.isEmpty())
        injector.stop();
    else if (!injector.isActive())
        injector.start(ROOM_MS);
}


void BoardLink::inject(int key)
// ----------------------------------------------------------------------------
//   Push a key of the board in the simulator, without sending it back
// ----------------------------------------------------------------------------
{
    boardHeld = key;
    injecting = true;
    key_push(key);
    injecting = false;
}
