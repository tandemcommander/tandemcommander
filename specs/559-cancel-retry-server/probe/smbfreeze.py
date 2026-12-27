# A relay for a network folder that can stop answering: 127.0.0.1:<port> -> 127.0.0.1:445.
#   python smbfreeze.py <port> <flag file> <seconds>
# While the flag file exists nothing is passed on, in either direction; the connection stays open. Ends after <seconds>.
import os
import socket
import sys
import threading
import time

port, flag, life = int(sys.argv[1]), sys.argv[2], float(sys.argv[3])
go = threading.Event()
go.set()


def watch():
    while True:
        if os.path.exists(flag):
            go.clear()
        else:
            go.set()
        time.sleep(0.01)


def relay(a, b):
    try:
        while True:
            data = a.recv(1 << 18)
            if not data:
                break
            go.wait()
            b.sendall(data)
    except OSError:
        pass
    for s in (a, b):
        try:
            s.close()
        except OSError:
            pass


def serve():
    listener = socket.create_server(("127.0.0.1", port))
    print("ready", flush=True)
    while True:
        a, _ = listener.accept()
        b = socket.create_connection(("127.0.0.1", 445))
        for s in (a, b):
            s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        threading.Thread(target=relay, args=(a, b), daemon=True).start()
        threading.Thread(target=relay, args=(b, a), daemon=True).start()


threading.Thread(target=watch, daemon=True).start()
threading.Thread(target=serve, daemon=True).start()
time.sleep(life)
