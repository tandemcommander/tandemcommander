# Feature 528 probe: an FTP server on 127.0.0.1 whose welcome never ends: python endless528.py PORT
import socket
import sys
import threading


def serve(c):
    line = b'220-' + b'w' * 90 + b'\r\n'
    try:
        while True:
            c.sendall(line * 600)
    except OSError:
        pass


s = socket.socket()
s.bind(('127.0.0.1', int(sys.argv[1])))
s.listen(4)
while True:
    threading.Thread(target=serve, args=(s.accept()[0],), daemon=True).start()
