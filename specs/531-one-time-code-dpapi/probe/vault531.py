"""Password blobs of Tandem Commander, made and read independently of the program (feature probe).

    python vault531.py old MASTER PLAIN          two hex lines: the 0.6.1 AES blob (signature 2) and verifier
    python vault531.py new MASTER PLAIN          one hex line: a blob under a Master Password (signature 4)
    python vault531.py oldest PLAIN              the scrambled text of the oldest FTP format, only plain ASCII letters
    python vault531.py scrambled PLAIN           one hex line: the scrambled blob (signature 1)
    python vault531.py read HEX [MASTER]         "<signature> <plain>" or "<signature> !<why>"

Formats: signature 1 = scrambled; 2 = salt 16, WinZip AE-2 style AES-256 (PBKDF2-HMAC-SHA1, 1000) of the
scrambled text, MAC 10; 3 = DPAPI (current user); 4 = PBKDF2-HMAC-SHA256 + AES-256-GCM.
"""
import ctypes
import ctypes.wintypes as wt
import hashlib
import hmac
import os
import re
import struct
import sys

from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from cryptography.hazmat.primitives.ciphers.aead import AESGCM

HERE = os.path.dirname(os.path.abspath(__file__))


def table():
    d = HERE
    while not os.path.exists(os.path.join(d, 'src', 'pwdmngr.cpp')):
        up = os.path.dirname(d)
        if up == d:
            d = os.environ['TC_ROOT']
            break
        d = up
    text = open(os.path.join(d, 'src', 'pwdmngr.cpp'), encoding='utf-8-sig').read()
    m = re.search(r'ScrambleTable\[256\]\s*=\s*\{(.*?)\};', text, re.S)
    t = [int(x) for x in re.findall(r'\d+', m.group(1))]
    assert len(t) == 256
    return t


def scramble(plain):
    t = table()
    n = len(plain)
    pad = ((n + 3) // 17) * 17 + 17 - 3 - n
    buf = b'A' * pad + b'%d%d%d' % (n % 10, n // 10 % 10, n // 100 % 10) + plain
    out, last = bytearray(), 31
    for b in buf:
        last = (last + b) % 255 + 1
        out.append(t[last])
    return bytes(out)


def unscramble(data):
    t = table()
    inv = {v: i for i, v in enumerate(t)}
    out, last = bytearray(), 31
    for b in data:
        x = inv[b] - 1 - (last % 255)
        if x <= 0:
            x += 255
        out.append(x)
        last = (last + x) % 255 + 1
    i = 0
    while i < len(out) and not 48 <= out[i] <= 57:
        i += 1
    n = (out[i] - 48) + 10 * (out[i + 1] - 48) + 100 * (out[i + 2] - 48)
    return bytes(out[len(out) - n:]) if n else b''


def ctr(key, data):  # WinZip: little-endian counter from 1
    e = Cipher(algorithms.AES(key), modes.ECB()).encryptor()
    out = bytearray()
    for i in range(0, len(data), 16):
        ks = e.update(struct.pack('<QQ', i // 16 + 1, 0))
        out += bytes(a ^ b for a, b in zip(data[i:i + 16], ks))
    return bytes(out)


def oldkeys(master, salt):
    k = hashlib.pbkdf2_hmac('sha1', master, salt, 1000, 66)
    return k[:32], k[32:64]


def dpapi(data):
    class B(ctypes.Structure):
        _fields_ = [('n', wt.DWORD), ('p', ctypes.POINTER(ctypes.c_char))]
    b = ctypes.create_string_buffer(data, len(data))
    ent = 'Tandem Commander saved password'.encode('utf-16-le')
    e = ctypes.create_string_buffer(ent, len(ent))
    i, x, o = B(len(data), b), B(len(ent), e), B()
    if not ctypes.windll.crypt32.CryptUnprotectData(ctypes.byref(i), None, ctypes.byref(x), None, None, 1, ctypes.byref(o)):
        raise ValueError('DPAPI refused')
    return ctypes.string_at(o.p, o.n)


def unpad(p):
    n = struct.unpack('<I', p[:4])[0]
    assert n <= len(p) - 4 and len(p) % 32 == 0
    return p[4:4 + n]


def read(blob, master):
    s = blob[0]
    if s == 1:
        return unscramble(blob[1:])
    if s == 2:
        k, m = oldkeys(master, blob[1:17])
        ct, mac = blob[17:-10], blob[-10:]
        if hmac.new(m, ct, hashlib.sha1).digest()[:10] != mac:
            raise ValueError('wrong master password')
        return unscramble(ctr(k, ct))
    if s == 3:
        return unpad(dpapi(blob[1:]))
    if s == 4:
        it = struct.unpack('<I', blob[1:5])[0]
        assert it >= 600000
        k = hashlib.pbkdf2_hmac('sha256', master, blob[5:21], it, 32)
        return unpad(AESGCM(k).decrypt(blob[21:33], blob[33:], blob[:33]))
    raise ValueError('unknown signature')


if __name__ == '__main__':
    cmd = sys.argv[1]
    if cmd == 'old':
        master, plain = sys.argv[2].encode(), sys.argv[3].encode()
        salt = os.urandom(16)
        k, m = oldkeys(master, salt)
        ct = ctr(k, scramble(plain))
        print((b'\x02' + salt + ct + hmac.new(m, ct, hashlib.sha1).digest()[:10]).hex())
        salt = os.urandom(16)
        k, m = oldkeys(master, salt)
        ct = ctr(k, os.urandom(16))
        print((salt + ct + hmac.new(m, ct, hashlib.sha1).digest()[:10]).hex())
    elif cmd == 'new':
        plain = sys.argv[3].encode()
        body = struct.pack('<I', len(plain)) + plain
        body += bytes(-len(body) % 32)
        head = b'\x04' + struct.pack('<I', 600000) + os.urandom(16)
        k = hashlib.pbkdf2_hmac('sha256', sys.argv[2].encode(), head[5:], 600000, 32)
        head += os.urandom(12)
        print((head + AESGCM(k).encrypt(head[21:33], body, head)).hex())
    elif cmd == 'oldest':
        plain, t = sys.argv[2].encode(), table()
        n = len(plain)
        size = ((n + 3) // 17) * 17 + 17 - 3 - n
        tail = b'%d%d%d' % (n % 10, n // 10 % 10, n // 100 % 10) + plain
        good = set(b'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789')
        pads = [b for b in range(1, 256) if not 48 <= b <= 57]

        def walk(last, left):  # depth first over the free padding bytes
            if left == 0:
                out = []
                for b in tail:
                    last = (last + b) % 255 + 1
                    if t[last] not in good:
                        return None
                    out.append(t[last])
                return bytes(out)
            if (last, left) in dead:
                return None
            for b in pads:
                nxt = (last + b) % 255 + 1
                if t[nxt] in good:
                    rest = walk(nxt, left - 1)
                    if rest is not None:
                        return bytes([t[nxt]]) + rest
            dead.add((last, left))
            return None
        dead = set()
        r = walk(31, size)
        print(r.decode() if r else '-')
    elif cmd == 'scrambled':
        print((b'\x01' + scramble(sys.argv[2].encode())).hex())
    else:
        blob = bytes.fromhex(sys.argv[2])
        try:
            print(blob[0], read(blob, sys.argv[3].encode() if len(sys.argv) > 3 else b'').decode('utf-8', 'replace'))
        except Exception as e:
            print(blob[0], '!' + type(e).__name__ + ' ' + str(e))
