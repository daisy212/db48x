#ifndef SIM_LINK_H
#define SIM_LINK_H
// ****************************************************************************
//  sim-link.h                                                    DB48X project
// ****************************************************************************
//
//   File Description:
//
//     Link of the simulator with the TCP server of a DBxxxx board
//     (db48x_ses/DBxxxx/DBx_tsk_tcp.c): the keys of each side act on both
//
//     Format of a message, the same in both directions:
//         TYPE length\n        TYPE: 1 to 8 capital letters, length: decimal
//         length bytes         text or binary, no end mark
//     A message of an unknown type is skipped thanks to its length: new types
//     can be added (stack as text, screen copy...) without changing the others.
//
//         HELLO   "1 CASIO50 DBu5g9_Va10t6": protocol, keyboard, program.
//                 Sent by both sides when the connection opens
//         PING    empty, every second. No message for 5 s: link closed
//         KEY     "P29" key pressed, "R29" key released (code K_xx, 1 to 50)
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
#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>

#include <functional>


class BoardLink : public QObject
// ----------------------------------------------------------------------------
//   Connection with the board, through a relay program
// ----------------------------------------------------------------------------
{
public:
    BoardLink(QObject *parent);
    ~BoardLink();

    void open(const QString &host);
    void close();
    bool isOpen() const         { return active; }

    // Key pushed in the simulator (> 0 pressed, 0 all released)
    static void keyPushed(int key);

    // Called when the board has answered (its name), and when the link is
    // lost (the reason). Not called by close()
    std::function<void(const QString &)> onOpened;
    std::function<void(const QString &)> onLost;

private:
    void send(const QByteArray &type, const QByteArray &payload = QByteArray());
    void receive();
    void message(const QByteArray &type, const QByteArray &payload);
    void lost(const QString &reason);
    void tick();
    void injectKeys();
    void inject(int key);

private:
    static BoardLink   *current;

    QProcess            relay;
    QTimer              pinger;         // PING, and loss of the board
    QTimer              injector;       // Keys that wait for room
    QElapsedTimer       heard;          // Time since the last bytes received
    QByteArray          input;          // Bytes not processed yet
    QList<int>          waiting;        // Keys of the board, for the simulator
    QList<int>          held;           // Keys held in the simulator
    int                 boardHeld;      // Last key of the board, 0 if released
    bool                active;         // Between open() and close()
    bool                greeted;        // HELLO received
    bool                injecting;      // This key comes from the board
};

#endif // SIM_LINK_H
