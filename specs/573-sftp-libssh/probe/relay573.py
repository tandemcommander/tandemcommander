# SPDX-License-Identifier: GPL-2.0-or-later
"""Feature 573: a line to an SSH server that the probe changes while it runs (127.0.0.1 only).

    python -I relay573.py PORT SERVER_PORT CONTROL_FILE LOG_FILE

The control file (read every 20 ms) says what the line does:
  pass        everything goes through              delay N   everything N ms later, in each direction
  rate N      N kB/s in each direction             stall     nothing is read or passed any more, the connections stay
  after N     the first N bytes of the server of each connection, then as 'stall'
The log has one line for each connection and each end, with the time.
"""
import queue
import socket
import sys
import threading
import time

PORT, SERVER, CONTROL, LOG = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3], sys.argv[4]
mode = ['pass', 0]
lock = threading.Lock()


def log(text):
    with lock, open(LOG, 'a', encoding='ascii') as f:
        f.write('%.3f %s\n' % (time.time(), text))


def control():
    while True:
        try:
            with open(CONTROL, encoding='ascii') as f:
                words = f.read().split()
            if words:
                mode[:] = [words[0], int(words[1]) if len(words) > 1 else 0]
        except (OSError, ValueError):
            pass
        time.sleep(0.02)


def stalled(passed, from_server):
    return mode[0] == 'stall' or mode[0] == 'after' and from_server and passed >= mode[1]


def reader(source, line, from_server):
    passed = 0
    try:
        while True:
            while stalled(passed, from_server):
                time.sleep(0.02)
            data = source.recv(mode[1] - passed if mode[0] == 'after' and from_server else 4096 if mode[0] == 'rate' else 1 << 17)
            passed += len(data)
            line.put((time.perf_counter() + (mode[1] / 1000 if mode[0] == 'delay' else 0), data))
            if not data:
                return
    except OSError:
        line.put((0, b''))


def writer(target, line, name):
    try:
        while True:
            at, data = line.get()
            wait = at - time.perf_counter()
            if wait > 0:
                time.sleep(wait)
            while mode[0] == 'stall':
                time.sleep(0.02)
            if not data:
                break
            if mode[0] == 'rate':
                time.sleep(len(data) / 1024 / mode[1])
            target.sendall(data)
    except OSError:
        pass
    log('end ' + name)
    try:
        target.shutdown(socket.SHUT_WR)
    except OSError:
        pass


def watch(client):
    """says when the program has closed the connection, also while nothing is read"""
    while True:
        try:
            if client.fileno() < 0 or client.recv(1, socket.MSG_PEEK) == b'':
                break
        except OSError:
            break
        time.sleep(0.02)
    log('closed by the program')


def main():
    threading.Thread(target=control, daemon=True).start()
    s = socket.socket()
    s.bind(('127.0.0.1', PORT))
    s.listen(50)
    log('ready')
    while True:
        client, _ = s.accept()
        log('connect')
        try:
            server = socket.create_connection(('127.0.0.1', SERVER), 10)
            server.settimeout(None)
        except OSError:
            client.close()
            continue
        for x in (client, server):
            x.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        up, down = queue.Queue(4000), queue.Queue(4000)
        for f, a in ((reader, (client, up, False)), (writer, (server, up, 'to the server')), (reader, (server, down, True)),
                     (writer, (client, down, 'to the program')), (watch, (client,))):
            threading.Thread(target=f, args=a, daemon=True).start()


main()
