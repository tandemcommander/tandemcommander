# SPDX-License-Identifier: GPL-2.0-or-later
"""A hostile SSH / SFTP server for the connection layer of the SFTP plug-in (features 538, 564, 572, 573) and its runner.

    python hostile_packets_server.py CLIENT_EXE [row name part] [--macs NAMES]

An SSH server written for this test (hashes and ciphers from the cryptography package, everything
else here), because a library server can send only well-formed packets. Every row of ROWS starts
one on 127.0.0.1 with its own free port, answers correctly up to the one hostile message the row
is about, and runs CLIENT_EXE (hostile_packets.exe, built by run_hostile_packets.cmd) against it.

A row passes when the client's heap stayed sound (exit code 0: no access violation, no double
free, no leak, no block of a size the server made up) and the steps ended as the row says:

    'ok'          every step succeeded (a correct server, or an odd one that must be tolerated)
    'fail STEP'   everything before STEP succeeded and STEP was refused, before the time-out
    'fail STEP N' the same, with the error code N (CSshLinkError, or the numbers of hostile_packets.cpp for a login)
    'late STEP'   the same, but the refusal may be the time-out (the server just went silent)
    'timeout STEP [MIN MAX]' STEP ended with the time-out (-9): not before it (in ms) and soon after it
    'stopped STEP MIN MAX' STEP ended because the user wanted it (-44), after that many ms
    'sound'       only the heap matters
    'ENTRIES n'   the listing ends well and has n entries
    'ok or fail'  the same, and when a step fails it is not by the time-out

and what a row asks for besides (feature 564): `agreed` - this text in the client's line about the
algorithms it agreed on; `server_breaks` - the client stops in the middle and this server fails over
it, which fails every other row; `sha1` - whether the plug-in would say that SHA-1 may be the trouble; `says` - the message of the failed step is exactly this one.

The name `memory` runs MEMORY_ROWS instead: no memory at every single place.

--macs: the server offers these MACs in every row that does not name its own ones, so one name runs
the whole suite with it; the rows that do (ETM_ROWS, NEW_ROWS) are left out then.

No step may take more than MAX_CPU ms of processor time.

Exit: 0 = every row passed, 1 = a row failed, 2 = nothing ran.
"""
import ctypes
import base64
import concurrent.futures
import hashlib
import hmac
import os
import re
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec, ed25519, mlkem, padding, rsa, utils, x25519
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from cryptography.hazmat.primitives.poly1305 import Poly1305

DISCONNECT, IGNORE, DEBUG, SERVICE_REQUEST, SERVICE_ACCEPT, EXT_INFO = 1, 2, 4, 5, 6, 7
KEXINIT, NEWKEYS = 20, 21
UA_REQUEST, UA_FAILURE, UA_SUCCESS, UA_BANNER = 50, 51, 52, 53
UA_60, UA_INFO_RESPONSE = 60, 61  # 60: PK_OK, PASSWD_CHANGEREQ or INFO_REQUEST
GLOBAL_REQUEST = 80
CH_OPEN, CH_CONFIRM, CH_FAILURE, CH_ADJUST, CH_DATA, CH_EXT_DATA = 90, 91, 92, 93, 94, 95
CH_EOF, CH_CLOSE, CH_REQUEST, CH_SUCCESS, CH_REQ_FAILURE = 96, 97, 98, 99, 100

FXP_INIT, FXP_VERSION, FXP_OPEN, FXP_CLOSE, FXP_READ, FXP_WRITE, FXP_LSTAT = 1, 2, 3, 4, 5, 6, 7
FXP_OPENDIR, FXP_READDIR, FXP_MKDIR, FXP_REALPATH, FXP_READLINK, FXP_SYMLINK = 11, 12, 14, 16, 19, 20
FXP_FSETSTAT, FXP_STAT = 10, 17
FXP_STATUS, FXP_HANDLE, FXP_DATA, FXP_NAME, FXP_ATTRS, FXP_EXTENDED = 101, 102, 103, 104, 105, 200

CHACHA, CTR = 'chacha20-poly1305@openssh.com', 'aes256-ctr'
GCM256, GCM128 = 'aes256-gcm@openssh.com', 'aes128-gcm@openssh.com'
X25519, X25519_OLD = 'curve25519-sha256', 'curve25519-sha256@libssh.org'
MLKEM = 'mlkem768x25519-sha256'
TRANSFER_SIZE = 1000000
P14 = int('FFFFFFFFFFFFFFFFC90FDAA22168C234C4C6628B80DC1CD129024E088A67CC74020BBEA63B139B22514A08798E3404DD'
          'EF9519B3CD3A431B302B0A6DF25F14374FE1356D6D51C245E485B576625E7EC6F44C42E9A637ED6B0BFF5CB6F406B7ED'
          'EE386BFB5A899FA5AE9F24117C4B1FE649286651ECE45B3DC2007CB8A163BF0598DA48361C55D39A69163FA8FD24CF5F'
          '83655D23DCA3AD961C62F356208552BB9ED529077096966D670C354E4ABC9804F1746C08CA18217C32905E462E36CE3B'
          'E39E772C180E86039B2783A2EC07A28FB5C55DF06F4C52C9DE2BCBF6955817183995497CEA956AE515D2261898FA0510'
          '15728E5A8AACAA68FFFFFFFFFFFFFFFF', 16)
P2 = int('FFFFFFFFFFFFFFFFC90FDAA22168C234C4C6628B80DC1CD129024E088A67CC74020BBEA63B139B22514A08798E3404DD'
         'EF9519B3CD3A431B302B0A6DF25F14374FE1356D6D51C245E485B576625E7EC6F44C42E9A637ED6B0BFF5CB6F406B7ED'
         'EE386BFB5A899FA5AE9F24117C4B1FE649286651ECE65381FFFFFFFFFFFFFFFF', 16)  # 1024 bits (group 2)

HOST_KEY = ec.generate_private_key(ec.SECP256R1())
HOST_KEY_RSA = rsa.generate_private_key(65537, 2048)
HOST_KEY_ED = ed25519.Ed25519PrivateKey.generate()
HOST_KEY_ED_2 = ed25519.Ed25519PrivateKey.generate()


def u32(n):
    return struct.pack('>I', n)


def st(data):
    data = data.encode() if isinstance(data, str) else data
    return u32(len(data)) + data


def mpint(n):
    return st(n.to_bytes(n.bit_length() // 8 + 1, 'big')) if n else u32(0)


class Reader:
    def __init__(self, data, pos=0):
        self.d, self.p = data, pos

    def raw(self, n):
        self.p += n
        return self.d[self.p - n:self.p]

    def u32(self):
        return struct.unpack('>I', self.raw(4))[0]

    def s(self):
        return self.raw(self.u32())


class ChaCha:
    block, clear_length = 8, True   # the length is not a part of the data that fill whole blocks

    def __init__(self, key, iv, mac_key=None):
        self.main, self.header = key[:32], key[32:64]

    @staticmethod
    def stream(key, seq, counter, data):
        nonce = struct.pack('<Q', counter) + struct.pack('>Q', seq)
        return Cipher(algorithms.ChaCha20(key, nonce), None).encryptor().update(data)

    def seal(self, seq, length, body):
        out = self.stream(self.header, seq, 0, u32(length)) + self.stream(self.main, seq, 1, body)
        return out + Poly1305.generate_tag(self.stream(self.main, seq, 0, bytes(32)), out)

    def open(self, seq, read):
        length = struct.unpack('>I', self.stream(self.header, seq, 0, read(4)))[0]
        body = self.stream(self.main, seq, 1, read(length))
        read(16)
        return body


class Ctr:
    """AES-CTR with one of MACS: of the plain packet, or (ETM) of the encrypted one with its length in the clear"""
    block = 16
    forge = None    # f(tag) -> the MAC to send instead

    def __init__(self, key, iv, mac_key, bits, mac):
        self.c = Cipher(algorithms.AES(key[:bits // 8]), modes.CTR(iv[:16])).encryptor()
        self.hash, self.clear_length = MACS[mac]
        self.mac_len = hashlib.new(self.hash).digest_size
        self.mac = mac_key[:self.mac_len]

    def tag(self, seq, data):
        return hmac.digest(self.mac, u32(seq) + data, self.hash)

    def seal(self, seq, length, body):
        if self.clear_length:
            data = u32(length) + self.c.update(body)
            tag = self.tag(seq, data)
        else:
            tag = self.tag(seq, u32(length) + body)
            data = self.c.update(u32(length) + body)
        return data + (self.forge(tag) if self.forge else tag)

    def open(self, seq, read):
        if self.clear_length:
            head = read(4)
            length = struct.unpack('>I', head)[0]
            assert length % 16 == 0 and 16 <= length <= 40000, 'the client sent the length %d' % length
            data = read(length)
            assert hmac.compare_digest(read(self.mac_len), self.tag(seq, head + data)), 'wrong MAC of the client'
            return self.c.update(data)
        first = self.c.update(read(16))
        length = struct.unpack('>I', first[:4])[0]
        plain = first + self.c.update(read(length - 12))
        assert hmac.compare_digest(read(self.mac_len), self.tag(seq, plain)), 'wrong MAC of the client'
        return plain[4:]


class Gcm:
    """AES-GCM of RFC 5647: the length in the clear, a tag of 16 bytes, no MAC (feature 572)"""
    block, clear_length, mac_len = 16, True, 16
    forge = None

    def __init__(self, key, iv, mac_key, bits):
        self.key, self.fixed, self.count = key[:bits // 8], iv[:4], int.from_bytes(iv[4:12], 'big')

    def nonce(self):
        out = self.fixed + self.count.to_bytes(8, 'big')
        self.count = (self.count + 1) % 2 ** 64
        return out

    def seal(self, seq, length, body):
        c = Cipher(algorithms.AES(self.key), modes.GCM(self.nonce())).encryptor()
        c.authenticate_additional_data(u32(length))
        data = u32(length) + c.update(body)
        c.finalize()
        return data + (self.forge(c.tag) if self.forge else c.tag)

    def open(self, seq, read):
        head = read(4)
        length = struct.unpack('>I', head)[0]
        assert length % 16 == 0 and 16 <= length <= 40000, 'the client sent the length %d' % length
        data = read(length)
        c = Cipher(algorithms.AES(self.key), modes.GCM(self.nonce(), read(16))).decryptor()
        c.authenticate_additional_data(head)
        return c.update(data) + c.finalize()


SHA256, SHA512 = 'hmac-sha2-256', 'hmac-sha2-512'
E256, E512, UMAC = 'hmac-sha2-256-etm@openssh.com', 'hmac-sha2-512-etm@openssh.com', 'umac-128-etm@openssh.com'
MACS = {SHA256: ('sha256', False), SHA512: ('sha512', False), E256: ('sha256', True), E512: ('sha512', True)}


class Closed(Exception):
    pass


def raw_public(key):
    return key.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)


def common_host_key(theirs, ours):
    r = Reader(theirs, 17)
    r.s()
    return next((n for n in r.s().decode().split(',') if n in ours.split(',')), None)


def common_kex(theirs, ours):
    """the method of this exchange: the first one of the client the server has too"""
    names = Reader(theirs, 17).s().decode().split(',')
    return next(n for n in names if n in ours.split(','))


class Server:
    """One connection. A row overrides single methods or attributes through its dict."""

    kex, c2s, s2c = 'ecdh-sha2-nistp256', CHACHA, CHACHA    # a cipher, or 'cipher|MACs offered with it'
    macs = SHA256               # what is offered with a cipher that names none; --macs changes it
    host_keys, compression = 'ecdsa-sha2-nistp256', 'none'
    ed_key = HOST_KEY_ED
    kex_prefix = ''             # put before the key exchange name in KEXINIT
    after_newkeys = None        # f(self): sent right after the server's first NEWKEYS
    rsa_signs = None            # the host key is an RSA key and signs with this method, whatever was agreed on
    host_key_blob = None        # replaces the host key of the key exchange reply
    make_signature = None       # f(self, r, s) -> the inner signature string
    dh_f, dh_k = None, None     # the server's DH value and the secret it leads to
    point = None                # the server's Curve25519 value instead of a right one; ECDH: what is made of the right point
    accepts = None              # the signature algorithms a login key is accepted with; None = all
    sign_algorithms = None      # the list the client has to have asked about, in this order
    gex = (P14, 2)
    kex_reply = None            # f(self, reply) -> the reply to send
    service_accept = u32(12) + b'ssh-userauth'
    methods = 'publickey,password,keyboard-interactive'
    slow_reader = False
    strict = False              # strict key exchange: the numbers of the packets start again after every NEWKEYS
    no_replies = False          # an answer to a channel request is a mistake of the client

    def __init__(self, conn, options):
        self.conn, self.buf = conn, b''
        self.tx, self.rx, self.tx_seq, self.rx_seq = None, None, 0, 0
        self.session_id = None
        self.handles = 0
        self.waiting = []           # what the client sent before its KEXINIT
        self.trouble = []           # what a correct client would not have done
        self.asked = []             # the signature algorithms of the login keys
        for name, value in options.items():
            setattr(self, name, value.__get__(self) if callable(value) else value)

    # ---- transport

    def read(self, n):
        while len(self.buf) < n:
            if self.slow_reader:
                time.sleep(0.001)
            data = self.conn.recv(9000 if self.slow_reader else 65536)
            if not data:
                raise Closed()
            self.buf += data
        out, self.buf = self.buf[:n], self.buf[n:]
        return out

    def recv(self):
        """the payload of the next packet that is not IGNORE / DEBUG / global noise"""
        while True:
            if self.rx:
                body = self.rx.open(self.rx_seq, self.read)
            else:
                body = self.read(struct.unpack('>I', self.read(4))[0])
            self.rx_seq = (self.rx_seq + 1) & 0xFFFFFFFF
            payload = body[1:len(body) - body[0]]
            if payload[0] == DISCONNECT:
                raise Closed()
            if payload[0] not in (IGNORE, DEBUG, EXT_INFO):
                return payload

    def pack(self, payload):
        """padding length, payload and padding of a correct packet"""
        block = self.tx.block if self.tx else 8
        head = 1 if self.tx and self.tx.clear_length else 5
        pad = block - (head + len(payload)) % block
        pad += block if pad < 4 else 0
        return bytes([pad]) + payload + b'P' * pad

    def send_body(self, body, length=None):
        """a packet with this body and, when given, another length field"""
        length = len(body) if length is None else length
        self.conn.sendall(self.tx.seal(self.tx_seq, length, body) if self.tx else u32(length) + body)
        self.tx_seq = (self.tx_seq + 1) & 0xFFFFFFFF

    def send(self, payload):
        self.send_body(self.pack(payload))

    # ---- key exchange

    def offer(self, name):
        cipher, _, macs = name.partition('|')
        return cipher, macs or self.macs

    def agree(self, theirs):
        """the ciphers of both directions, as RFC 4253 7.1 says: the first name of the client the server has too"""
        r, lists = Reader(theirs, 17), []
        for _ in range(8):
            lists.append(r.s().decode().split(','))
        (c2s, c2s_macs), (s2c, s2c_macs) = self.offer(self.c2s), self.offer(self.s2c)
        offers = [self.kex, self.host_keys, c2s, s2c, c2s_macs, s2c_macs, self.compression, self.compression]
        common = [next((n for n in theirs if n in ours.split(',')), None) for theirs, ours in zip(lists, offers)]
        for i, cipher in ((4, common[2]), (5, common[3])):
            if cipher and 'gcm' in cipher and 'aes' in str(lists[i]):
                self.trouble.append('a MAC is offered as a cipher')
        for i, cipher in ((4, common[2]), (5, common[3])):
            if cipher and ('gcm' in cipher or cipher == CHACHA):
                common[i] = common[i] or 'none' # the cipher brings its own
        if None in common:      # the client has to find that out as well, and to say it
            while self.conn.recv(65536):
                pass
            raise Closed()

        def make(cipher, mac):
            if 'gcm' in cipher:
                return lambda key, iv, mac_key: Gcm(key, iv, mac_key, int(cipher[3:6]))
            return ChaCha if cipher == CHACHA else lambda key, iv, mac_key: Ctr(key, iv, mac_key, int(cipher[3:6]), mac)
        return make(common[2], common[4]), make(common[3], common[5])

    def kexinit(self):
        (c2s, c2s_macs), (s2c, s2c_macs) = self.offer(self.c2s), self.offer(self.s2c)
        lists = [self.kex_prefix + self.kex, self.host_keys, c2s, s2c, c2s_macs, s2c_macs, self.compression,
                 self.compression, '', '']
        return bytes([KEXINIT]) + os.urandom(16) + b''.join(st(x) for x in lists) + b'\0' + u32(0)

    def exchange(self, client_kexinit=None):
        mine = self.kexinit()
        self.send(mine)
        theirs = client_kexinit or self.recv()
        while theirs[0] != KEXINIT:  # requests that were on their way already
            assert theirs[0] >= 80 or theirs[0] == UA_INFO_RESPONSE, theirs[0]
            self.waiting.append(theirs)
            theirs = self.recv()
        # RFC 8308 2.1 and the strict exchange: both words belong to the first exchange only
        words = [w for w in Reader(theirs, 17).s().decode().split(',') if w.startswith(('ext-info-', 'kex-strict-'))]
        if self.session_id and words:
            self.trouble.append('a renewal offers %s' % words)
        if not self.session_id and len(words) != 2:
            self.trouble.append('the first exchange offers %s' % words)
        rx, tx = self.agree(theirs)
        blob = self.host_key_blob
        ed = common_host_key(theirs, self.host_keys) == 'ssh-ed25519'
        if blob is None and ed:
            blob = st('ssh-ed25519') + st(raw_public(self.ed_key))
        if blob is None and self.rsa_signs:
            numbers = HOST_KEY_RSA.public_key().public_numbers()
            blob = st('ssh-rsa') + mpint(numbers.e) + mpint(numbers.n)
        if blob is None:
            q = HOST_KEY.public_key().public_bytes(serialization.Encoding.X962,
                                                   serialization.PublicFormat.UncompressedPoint)
            blob = st('ecdsa-sha2-nistp256') + st('nistp256') + st(q)
        prefix = st(self.v_c) + st(b'SSH-2.0-tchostile') + st(theirs) + st(mine) + st(blob)
        name, secret = hashlib.sha256, None
        chosen = common_kex(theirs, self.kex)
        if chosen == MLKEM:
            # draft-ietf-sshm-mlkem-hybrid-kex: both parts behind each other; the secret is a string, not a number
            q_c = Reader(self.recv(), 1).s()
            if len(q_c) != 1184 + 32:
                self.trouble.append('the client sends %d bytes for %s' % (len(q_c), MLKEM))
            shared, q_s = mlkem.MLKEM768PublicKey.from_public_bytes(q_c[:1184]).encapsulate()
            key = x25519.X25519PrivateKey.generate()
            shared += key.exchange(x25519.X25519PublicKey.from_public_bytes(q_c[1184:]))
            q_s += raw_public(key)
            if self.point:
                q_s = self.point(q_s)
            secret = st(hashlib.sha256(shared).digest())
            middle, value, number = st(q_c) + st(q_s), st(q_s), 31
        elif chosen.startswith('ecdh'):
            q_c = Reader(self.recv(), 1).s()
            key = ec.generate_private_key(ec.SECP256R1())
            q_s = key.public_key().public_bytes(serialization.Encoding.X962,
                                                serialization.PublicFormat.UncompressedPoint)
            k = int.from_bytes(key.exchange(ec.ECDH(), ec.EllipticCurvePublicKey.from_encoded_point(
                ec.SECP256R1(), q_c)), 'big')
            if self.point:
                q_s = self.point(q_s)
            middle, value, number = st(q_c) + st(q_s), st(q_s), 31
        elif chosen.startswith('curve25519'):
            q_c = Reader(self.recv(), 1).s()
            key = x25519.X25519PrivateKey.generate()
            q_s, k = raw_public(key), 1
            if self.point is None:
                k = int.from_bytes(key.exchange(x25519.X25519PublicKey.from_public_bytes(q_c)), 'big')
            else:
                q_s = self.point
            middle, value, number = st(q_c) + st(q_s), st(q_s), 31
        else:
            head, number, (p, g) = b'', 31, (P14, 2)
            if 'exchange' in chosen:
                request = Reader(self.recv(), 1)
                sizes = request.raw(12)
                if sizes != struct.pack('>III', 2048, 4096, 8192): # a smaller group is weaker than with libssh2
                    self.trouble.append('asks for a group of %d, %d, %d bits' % struct.unpack('>III', sizes))
                p, g = self.gex
                self.send(bytes([31]) + mpint(p) + mpint(g))
                head, number = sizes + mpint(p) + mpint(g), 33
            e = int.from_bytes(Reader(self.recv(), 1).s(), 'big')
            y = int.from_bytes(os.urandom(32), 'big')
            f, k = (pow(g, y, p), pow(e, y, p)) if self.dh_f is None else (self.dh_f, self.dh_k)
            middle, value = head + mpint(e) + mpint(f), mpint(f)
        secret = secret or mpint(k)
        h = name(prefix + middle + secret).digest()
        self.session_id = self.session_id or h
        if ed:
            inner = self.ed_key.sign(h)
            inner = self.make_signature(inner, None) if self.make_signature else inner
        elif self.rsa_signs:
            inner = HOST_KEY_RSA.sign(h, padding.PKCS1v15(), hashes.SHA512() if '512' in self.rsa_signs else hashes.SHA256())
        else:
            r, s = utils.decode_dss_signature(HOST_KEY.sign(h, ec.ECDSA(hashes.SHA256())))
            inner = self.make_signature(r, s) if self.make_signature else mpint(r) + mpint(s)
        reply = bytes([number]) + st(blob) + value + st(st('ssh-ed25519' if ed else self.rsa_signs or 'ecdsa-sha2-nistp256') + st(inner))
        self.send(self.kex_reply(reply) if self.kex_reply else reply)

        def derive(letter):
            out = name(secret + h + letter + self.session_id).digest()
            while len(out) < 64:
                out += name(secret + h + out).digest()
            return out
        self.send(bytes([NEWKEYS]))
        self.tx = tx(derive(b'D'), derive(b'B'), derive(b'F'))
        self.tx_seq = 0 if self.strict else self.tx_seq
        if self.after_newkeys:
            self.after_newkeys()
        while self.recv()[0] != NEWKEYS:
            pass
        self.rx = rx(derive(b'C'), derive(b'A'), derive(b'E'))
        self.rx_seq = 0 if self.strict else self.rx_seq

    # ---- the session

    def run(self):
        self.conn.sendall(b'SSH-2.0-tchostile\r\n')
        line = b''
        while not line.endswith(b'\n'):
            line += self.read(1)
        self.v_c = line.strip()
        self.exchange()
        while True:
            p = self.waiting.pop(0) if self.waiting else self.recv()
            r = Reader(p, 1)
            if p[0] == KEXINIT:
                self.exchange(p)
            elif p[0] == SERVICE_REQUEST:
                self.on_service()
            elif p[0] in (UA_REQUEST, UA_INFO_RESPONSE):
                self.on_auth(p)
            elif p[0] == CH_OPEN:
                r.s()
                self.peer = r.u32()
                self.on_open()
            elif p[0] == CH_REQUEST:
                r.u32()
                r.s()
                if r.raw(1) != b'\0':
                    self.on_request()
            elif p[0] == CH_DATA:
                r.u32()
                self.on_data(r.s())
            elif p[0] in (CH_SUCCESS, CH_REQ_FAILURE) and self.no_replies:
                self.trouble.append('answers a request that wants no answer')
            elif p[0] == CH_CLOSE:
                self.send(bytes([CH_CLOSE]) + u32(self.peer))

    def on_service(self):
        self.send(bytes([SERVICE_ACCEPT]) + self.service_accept)

    def on_auth(self, p):
        r = Reader(p, 1)
        method = b''
        if p[0] == UA_REQUEST:
            r.s()
            r.s()
            method = r.s()
        if method == b'none':
            self.send(bytes([UA_FAILURE]) + st(self.methods) + b'\0')
        elif method == b'publickey':
            signed, algorithm, key = r.raw(1) != b'\0', r.s(), r.s()
            if self.asked[-1:] != [algorithm.decode()]: # a client may ask first and sign then
                self.asked.append(algorithm.decode())
            if not self.login_key(algorithm.decode(), key, p[:r.p], r.s() if signed else None):
                self.send(bytes([UA_FAILURE]) + st(self.methods) + b'\0')
            elif signed:
                self.on_login()
            else:
                self.on_probe(algorithm, key)
        elif method == b'keyboard-interactive':
            self.on_kbdint()
        else:
            self.on_login()

    def login_key(self, algorithm, key, request, signature):
        """FALSE: refused. A SHA-1 signature, asked for or sent, is a mistake of the client in every row."""
        if algorithm == 'ssh-rsa' or signature and b'ssh-rsa' in signature[:11]:
            self.trouble.append('SHA-1: the client uses %s' % algorithm)
        if signature is not None:
            r, k = Reader(signature), Reader(key)
            name, value, kind = r.s().decode(), r.s(), k.s().decode()
            data = st(self.session_id) + request
            assert name == algorithm, 'a signature %s for %s' % (name, algorithm)
            if kind == 'ssh-rsa':
                e, n = int.from_bytes(k.s(), 'big'), int.from_bytes(k.s(), 'big')
                rsa.RSAPublicNumbers(e, n).public_key().verify(value, data, padding.PKCS1v15(), {
                    'rsa-sha2-256': hashes.SHA256, 'rsa-sha2-512': hashes.SHA512}[name]())
            elif kind == 'ssh-ed25519':
                ed25519.Ed25519PublicKey.from_public_bytes(k.s()).verify(value, data)
            else:
                k.s()
                v = Reader(value)
                ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), k.s()).verify(utils.encode_dss_signature(
                    int.from_bytes(v.s(), 'big'), int.from_bytes(v.s(), 'big')), data, ec.ECDSA(hashes.SHA256()))
        return self.accepts is None or algorithm in self.accepts

    def on_probe(self, algorithm, key):
        self.send(bytes([UA_60]) + st(algorithm) + st(key))

    def on_kbdint(self):
        self.send(bytes([UA_60]) + st('') + st('') + st('') + u32(1) + st('Password: ') + b'\0')

    def on_login(self):
        self.send(bytes([UA_SUCCESS]))

    def on_open(self):
        self.confirm()

    def confirm(self, window=1 << 21, packet=32768):
        self.send(bytes([CH_CONFIRM]) + u32(self.peer) + u32(7) + u32(window) + u32(packet))

    def on_request(self):
        self.send(bytes([CH_SUCCESS]) + u32(self.peer))

    # ---- SFTP

    sftp_in = b''

    def data(self, raw):
        for i in range(0, len(raw), 30000):
            part = raw[i:i + 30000]
            self.send(bytes([CH_DATA]) + u32(self.peer) + st(part))

    def fxp(self, kind, body, length=None):
        body = bytes([kind]) + body
        self.data(u32(len(body) if length is None else length) + body)

    def on_data(self, data):
        self.sftp_in += data
        while len(self.sftp_in) >= 4:
            n = struct.unpack('>I', self.sftp_in[:4])[0]
            if len(self.sftp_in) < 4 + n:
                break
            p, self.sftp_in = self.sftp_in[4:4 + n], self.sftp_in[4 + n:]
            if p[0] == FXP_INIT:
                self.on_init()
            else:
                self.on_sftp(p[0], p[1:5], Reader(p, 5))

    def on_init(self):
        self.fxp(FXP_VERSION, u32(3))

    def status(self, rid, code=0, message=''):
        self.fxp(FXP_STATUS, rid + u32(code) + st(message) + st(''))

    def on_sftp(self, kind, rid, r):
        """a correct server; a row's `answers` {kind: f(self, rid, count)} goes first"""
        self.counts = getattr(self, 'counts', {})
        self.counts[kind] = count = self.counts.get(kind, 0) + 1
        special = getattr(self, 'answers', {}).get(kind)
        if special:
            special(self, rid, count)
        elif kind in (FXP_OPEN, FXP_OPENDIR):
            self.fxp(FXP_HANDLE, rid + st('h1'))
        elif kind == FXP_READ:
            if count == 1:
                self.fxp(FXP_DATA, rid + st(b'x' * 500))
            else:
                self.status(rid, 1)
        elif kind == FXP_READDIR:
            if count == 1:
                self.fxp(FXP_NAME, rid + u32(2) + entry('a') + entry('b'))
            else:
                self.status(rid, 1)
        elif kind in (FXP_READLINK, FXP_REALPATH):
            self.fxp(FXP_NAME, rid + u32(1) + entry('/target'))
        elif kind == FXP_LSTAT:
            self.fxp(FXP_ATTRS, rid + ATTRS)
        else:
            self.status(rid)


ATTRS = u32(1 | 2 | 4 | 8) + struct.pack('>Q', 1234) + u32(0) * 2 + u32(0o100644) + u32(0) * 2


def entry(name, long_name=None, attrs=ATTRS):
    return st(name) + st(long_name if long_name is not None else 'l ' + name) + attrs


# ---- key files that must be refused

def pem(kind, data):
    return ('-----BEGIN %s-----\n%s-----END %s-----\n' % (kind, base64.encodebytes(data).decode(), kind)).encode()


def openssh_key(rounds=16, salt=bytes(16), kdf_options=None, keys=1, public=b'p' * 51, private=bytes(64)):
    return pem('OPENSSH PRIVATE KEY', b'openssh-key-v1\0' + st('aes256-ctr') + st('bcrypt') +
               st(st(salt) + u32(rounds) if kdf_options is None else kdf_options) + u32(keys) + st(public) +
               (private if isinstance(private, bytes) else private()))


def der(tag, *parts):
    data = b''.join(parts)
    size = len(data)
    return bytes([tag]) + (bytes([size]) if size < 128 else bytes([0x82]) + struct.pack('>H', size)) + data


def oid(text):
    return der(6, bytes.fromhex(text))


def costly_pkcs8(rounds):
    """PBES2 with PBKDF2 / HMAC-SHA256 and AES-256-CBC; nobody gets as far as the data"""
    kdf = der(0x30, oid('2a864886f70d01050c'), der(0x30, der(4, bytes(16)), der(2, rounds.to_bytes(5, 'big').lstrip(b'\0')),
                                                  der(0x30, oid('2a864886f70d0209'), b'\x05\0')))
    cipher = der(0x30, oid('60864801650304012a'), der(4, bytes(16)))
    return pem('ENCRYPTED PRIVATE KEY', der(0x30, der(0x30, oid('2a864886f70d01050d'), der(0x30, kdf, cipher)), der(4, bytes(64))))


def halves(outside, inside, behind):
    """an Ed25519 file without a passphrase; 0 = the public half that belongs to the secret, 1 = of another key"""
    public = [raw_public(HOST_KEY_ED), raw_public(HOST_KEY_ED_2)]
    secret = HOST_KEY_ED.private_bytes(serialization.Encoding.Raw, serialization.PrivateFormat.Raw, serialization.NoEncryption())
    private = b'chckchck' + st('ssh-ed25519') + st(public[inside]) + st(secret + public[behind]) + st('me')
    private += bytes(range(1, 9))[:-len(private) % 8]
    return pem('OPENSSH PRIVATE KEY', b'openssh-key-v1\0' + st('none') + st('none') + st('') + u32(1) +
               st(st('ssh-ed25519') + st(public[outside])) + st(private))


KEY_FILES = {
    'key-halves-right': halves(0, 0, 0),
    'key-halves-outside': halves(1, 0, 0),
    'key-halves-inside': halves(0, 1, 0),
    'key-halves-behind': halves(0, 0, 1),
    'key-halves-both': halves(1, 1, 1),
    'key-costly': costly_pkcs8(4000000000),
    'key-rounds-7fffffff': openssh_key(rounds=0x7FFFFFFF),
    'key-rounds-ffffffff': openssh_key(rounds=0xFFFFFFFF),
    'key-rounds-0': openssh_key(rounds=0),
    'key-salt-empty': openssh_key(salt=b''),
    'key-kdf-options-empty': openssh_key(kdf_options=b''),
    'key-private-empty': openssh_key(private=lambda: st(b'')),
    'key-private-not-a-block': openssh_key(private=lambda: st(bytes(61))),
    'key-private-false-length': openssh_key(private=lambda: u32(0xFFFFFFF0) + bytes(64)),
    'key-container-cut': pem('OPENSSH PRIVATE KEY', b'openssh-key-v1\0' + u32(10) + b'aes'),
    'key-putty': b'PuTTY-User-Key-File-3: ssh-rsa\nEncryption: none\n',
    'key-container-empty': pem('OPENSSH PRIVATE KEY', b''),
    'key-der-indefinite': pem('RSA PRIVATE KEY', b'\x30\x80' + b'\x02\x80' * 9),
    'key-der-false-length': pem('RSA PRIVATE KEY', b'\x30\x84\xff\xff\xff\xf0' + b'\x02\x01\x00' * 9),
    'key-der-zeros': pem('RSA PRIVATE KEY', b'\x30\x1b' + b'\x02\x01\x00' * 9),
}


# ---- the rows

def raw(body, length=None):
    """answers the service request with a raw packet (after NEWKEYS)"""
    return dict(on_service=lambda self: self.send_body(body, length))


def early(f):
    """before a login: a message sent right after NEWKEYS, then a normal session"""
    return dict(after_newkeys=f)


def sftp(kind, f, **more):
    return dict(answers={kind: f}, **more)


def msg(*parts):
    data = b''.join(parts)
    return lambda self, *unused: self.send(data)


def on_channel(f):
    """the channel is confirmed, then f, then the subsystem request is answered as usual"""
    def request(self):
        f(self)
        self.send(bytes([CH_SUCCESS]) + u32(self.peer))
    return dict(on_request=request)


def exit_signal(self, name, length=None):
    self.send(bytes([CH_REQUEST]) + u32(self.peer) + st('exit-signal') + b'\0' +
              (st(name) if length is None else u32(length) + name) + b'\0' + st('m') + st(''))


def pattern(offset, count):
    """the file of the transfers, as TRANSFER_BYTE of the client"""
    return bytes((i * 7 + (i >> 8)) & 255 for i in range(offset, min(offset + count, TRANSFER_SIZE)))


def stderr_text(self):
    self.send(bytes([CH_EXT_DATA]) + u32(self.peer) + u32(1) + st('warning ' * 25))


def global_request(self):
    self.send(bytes([GLOBAL_REQUEST]) + st('keepalive@openssh.com') + b'\1')


def channel_request(self):
    self.send(bytes([CH_REQUEST]) + u32(self.peer) + st('keepalive@openssh.com') + b'\1')


def silent_after(noise):
    """once: ten messages the client answers while its upload fills the socket, then silence past its
    time-out. The write that waited behind an answer is given up; the close comes with a shorter buffer."""
    def step(self):
        if getattr(self, 'was_silent', False):
            return
        self.was_silent = True
        for _ in range(10):
            noise(self)
        time.sleep(5)
    return step


def silent_server(self, kind, rid, r):
    """never answers, only empties the socket. The client's keepalive message had to wait for the socket once;
    when it has gone out nothing is left to send, and the time-out has to end the wait before the server gives up (after 5 s)."""
    if kind not in (FXP_MKDIR, FXP_OPENDIR):
        return Server.on_sftp(self, kind, rid, r)
    end = time.time() + 5
    self.conn.settimeout(0.2)
    while time.time() < end:
        try:
            self.conn.recv(65536)
        except TimeoutError:
            pass
    raise Closed()


def slow_answer(seconds):
    """answers late, but well before the time-out of the client (4 s); reads nothing meanwhile"""
    def answer(self, rid, count):
        time.sleep(seconds)
        self.status(rid)
    return answer


def busy_answer(seconds, message, reply=lambda self, rid: self.status(rid), every=0.5):
    """the answer comes late (or never); meanwhile the server sends `message` again and again"""
    def answer(self, rid, count):
        end = time.time() + seconds
        while time.time() < end:
            time.sleep(every)
            message(self)
        if not reply:
            raise Closed()
        reply(self, rid)
    return answer


def request_failure(self):
    """what a server answers to a keepalive message"""
    self.send(bytes([82]))


def ignored(self):
    self.send(bytes([IGNORE]) + st(b'i' * 40))


def empty_data(self):
    self.send(bytes([CH_DATA]) + u32(self.peer) + u32(0))


def channel_success(self):
    self.send(bytes([CH_SUCCESS]) + u32(self.peer))


def in_pieces(self, rid, size, pieces, pause, kind=FXP_DATA, answer=None):
    """one message (DATA with `size` bytes, or another answer) in small pieces"""
    raw, send_body = [], self.send_body

    def keep(body, length=None):
        raw.append(self.tx.seal(self.tx_seq, len(body), body))
        self.tx_seq += 1
    self.send_body = keep
    self.fxp(kind, rid + (answer or st(b'x' * size)))
    self.send_body = send_body
    raw = b''.join(raw)
    step = len(raw) // pieces + 1
    for i in range(0, len(raw), step):
        self.conn.sendall(raw[i:i + step])
        time.sleep(pause)


def trickle(self, rid, count):
    """slower than the time-out, but never silent for long"""
    if count > 1:
        return self.status(rid, 1)
    in_pieces(self, rid, 900, 10, 0.7)


def data_in_messages(self, rid, count):
    """one answer in six complete channel messages, 5 s in all: only whole messages arrive, never a part of one"""
    if count > 1:
        return self.status(rid, 1)
    body = bytes([FXP_DATA]) + rid + st(b'x' * 900)
    raw = u32(len(body)) + body
    step = len(raw) // 6 + 1
    for i in range(0, len(raw), step):
        time.sleep(1 if i else 0)
        self.data(raw[i:i + step])


def drained_slowly():
    """an upload of which 80 KB are taken in small portions, 4.5 s in all, before anything more is answered. It happens
    when many requests are on their way: two of them, as at the start, fit whole into the buffers of the system. The client sees of it only what its own system hands over, in lumps; it ends about 2 s before the server is through."""
    options = transfer((), CHACHA)
    on_sftp = options['on_sftp']

    def step(self, kind, rid, r):
        if kind == FXP_WRITE and getattr(self, 'transfers', 0) == 15 and not hasattr(self, 'drained'):
            self.drained = True
            for _ in range(9):
                time.sleep(0.5)
                self.buf += self.conn.recv(9000)
        on_sftp(self, kind, rid, r)
    return dict(options, on_sftp=step)


def rekey_within_keepalive(self, rid, count):
    """a key exchange whose end arrives while the client (option "late") sleeps between its receive and
    its wait: the keepalive message, due by then, finishes the exchange. The answer comes later."""
    time.sleep(0.4)

    def send(payload):
        if payload[0] == 31:
            time.sleep(0.4)
        Server.send(self, payload)
    self.send = send
    self.exchange()
    del self.send
    time.sleep(0.5)
    self.status(rid)


def trickle_after(self, rid, count):
    """answers, then sends data nobody asked for and never answers the closing of the channel"""
    self.status(rid)
    in_pieces(self, b'late', 3000, 25, 0.25)
    raise Closed()


def stops_reading(noise, at=5):
    """an upload whose server stops reading for good and has sent messages the client has not read yet"""
    def on_sftp(self, kind, rid, r):
        if kind != FXP_WRITE:
            return Server.on_sftp(self, kind, rid, r)
        self.writes = getattr(self, 'writes', 0) + 1
        if self.writes < at:
            return self.status(rid)
        for _ in range(20):
            noise(self)
            time.sleep(0.02)
        time.sleep(6.5)
        raise Closed()
    return on_sftp


def reset_after(noise):
    """the same, then the connection is reset while the answers wait"""
    def step(self):
        for _ in range(20):
            noise(self)
        time.sleep(0.5)
        self.conn.recv(10000)
        time.sleep(0.5)
        self.conn.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack('hh', 1, 0))
        self.conn.close()
        raise Closed()
    return step


def transfer(at, before, after=None, noise=None, window=1 << 21, pause=0, every=4, first=0, **more):
    """a correct server that reads slowly; at the requests `at` it starts a key exchange (cipher
    before -> after), at every third one it sends `noise`, a message the client answers or skips. The length of the handle keeps the packets off the block size by itself."""
    def step(self, count):
        if pause and count % every == 0 and count >= first:
            time.sleep(pause)
        if noise and count % 3 == 0:
            noise(self)
        if count in at:
            self.c2s = self.s2c = after or before
            self.exchange()

    def on_read(self, rid, r, count):
        r.s()
        offset, size = struct.unpack('>Q', r.raw(8))[0], r.u32()
        step(self, count)
        if offset >= TRANSFER_SIZE:
            self.status(rid, 1)
        else:
            self.fxp(FXP_DATA, rid + st(pattern(offset, size)))

    def on_write(self, rid, r, count):
        r.s()
        offset, data = struct.unpack('>Q', r.raw(8))[0], r.s()
        if data != pattern(offset, len(data)):
            self.trouble.append('wrong data at %d' % offset)
        step(self, count)
        self.credit = getattr(self, 'credit', 0) + len(data)
        if self.credit >= window // 2:
            self.send(bytes([CH_ADJUST]) + u32(self.peer) + u32(self.credit))
            self.credit = 0
        self.status(rid)

    def on_sftp(self, kind, rid, r):
        if kind not in (FXP_READ, FXP_WRITE):
            return Server.on_sftp(self, kind, rid, r)
        self.transfers = getattr(self, 'transfers', 0) + 1
        (on_read if kind == FXP_READ else on_write)(self, rid, r, self.transfers)
    return dict(c2s=before, s2c=before, slow_reader=True, on_sftp=on_sftp,
                on_open=lambda self: self.confirm(window), answers={
        FXP_OPEN: lambda self, rid, n: self.fxp(FXP_HANDLE, rid + st('h1xxxxxxxx'))}, **more)


def rekey(self, *unused):
    """the server starts a second key exchange, with the other cipher"""
    self.c2s = self.s2c = CTR if self.s2c == CHACHA else CHACHA
    self.exchange_from_server = True
    self.exchange()


def rekey_other_host(self, rid, count):
    """the renewal is right in itself, but it is the key of another server"""
    self.ed_key = HOST_KEY_ED_2
    rekey_then_status(self, rid, count)


def rekey_then_status(self, rid, count):
    rekey(self)
    self.status(rid)


def drop(self, data=b''):
    if data:
        self.data(data)
    raise Closed()


def end_of_channel(kind, data):
    """part of a message, then EOF or CLOSE of the channel; the connection stays open"""
    def answer(self, rid, count):
        if data:
            self.data(data)
        self.send(bytes([kind]) + u32(self.peer))
    return answer


def end_during_write(end):
    """the window is used up by INIT, so the next request waits for more; then comes the end"""
    def init(self):
        self.fxp(FXP_VERSION, u32(3))
        time.sleep(0.5)
        end(self)
    return init


def names(count, *entries, length=None):
    def answer(self, rid, n):
        if n == 1:
            self.fxp(FXP_NAME, rid + u32(count) + b''.join(entries), length)
        else:
            self.status(rid, 1)
    return answer


def link(length, name=b'/target'):
    return lambda self, rid, n: self.fxp(FXP_NAME, rid + u32(1) + u32(length) + name)


ALGS = 'server-sig-algs'
OK, SOUND = 'ok', 'sound'
CTRS = dict(c2s=CTR, s2c=CTR)
G14 = 'diffie-hellman-group14-sha256'
GEX = 'diffie-hellman-group-exchange-sha256'
BIG = 0xFFFFFFF0

def rekey_with_half_packet(self, rid, count):
    """KEXINIT and the first half of an IGNORE packet arrive together, the other half later: the
    key exchange the client starts inside its packet reader begins to read that packet"""
    mine, raw = self.kexinit(), []
    for payload in (mine, bytes([IGNORE]) + st(b'i' * 400)):
        body = self.pack(payload)
        raw.append(self.tx.seal(self.tx_seq, len(body), body))
        self.tx_seq += 1
    self.conn.sendall(raw[0] + raw[1][:200])
    time.sleep(0.5)
    self.conn.sendall(raw[1][200:])
    self.kexinit = lambda: mine
    self.send = lambda p: None if p is mine else type(self).send(self, p)
    self.exchange()
    self.status(rid)


def send_body_in_two(self, body, length=None):
    length = len(body) if length is None else length
    raw = self.tx.seal(self.tx_seq, length, body) if self.tx else u32(length) + body
    cut = min(self.cut, len(raw) - 1) if self.cut else len(raw)
    self.conn.sendall(raw[:cut])
    if raw[cut:]:
        time.sleep(0.15)
        self.conn.sendall(raw[cut:])
    self.tx_seq = (self.tx_seq + 1) & 0xFFFFFFFF


def slow_rekey(before, after, cut, **more):
    """a key exchange (from cipher to cipher) whose packets all arrive in two parts"""
    def answer(self, rid, count):
        self.cut, self.c2s, self.s2c = cut, after, after
        self.exchange()
        self.cut = 0
        self.status(rid)
    return dict(c2s=before, s2c=before, cut=0, send_body=send_body_in_two, answers={FXP_MKDIR: answer}, **more)


# ---- feature 575

def listing(each, most, size=1):
    """the same answer with `each` entries again and again, `most` entries altogether (None = no end)"""
    one = st(b'n' * size) + st('') + u32(0)
    part = u32(each) + one * each

    def answer(self, rid, n):
        if most is not None and (n - 1) * each >= most:
            return self.status(rid, 1)
        self.fxp(FXP_NAME, rid + part)
    return answer


def in_crumbs(data, pause):
    """the answer to a request, a byte at a time"""
    def answer(self, rid, count):
        body = bytes([FXP_STATUS]) + rid + u32(0) + st(data) + st('')
        for byte in u32(len(body)) + body:
            self.data(bytes([byte]))
            time.sleep(pause)
    return answer


def small_parts(size, pause, most=None):
    def answer(self, rid, count):
        time.sleep(pause)
        if most is not None and count > most:
            return self.status(rid, 1)
        self.fxp(FXP_DATA, rid + st(b'x' * size))
    return answer


def crumbs_of_window(self, rid, count):
    while True:
        time.sleep(0.3)
        self.send(bytes([CH_ADJUST]) + u32(self.peer) + u32(20))


def slow_kexinit(self, body, length=None):
    if self.tx_seq == 0:
        for byte in u32(len(body)) + body:
            self.conn.sendall(bytes([byte]))
            time.sleep(0.3)
    Server.send_body(self, body, length)


def with_date(refuse=False, silent=False):
    """an upload whose date has to come behind the last write and in front of the close"""
    row = transfer((), CHACHA)
    before = row['on_sftp']

    def on_sftp(self, kind, rid, r):
        self.order = getattr(self, 'order', []) + [kind]
        if kind == FXP_FSETSTAT:
            r.s()
            if r.u32() != 8 or abs(r.u32() - time.time()) > 60 or r.u32() != 1234567890:
                self.trouble.append('another date')
            if not silent:
                self.status(rid, 3 if refuse else 0)
            return
        if kind == FXP_CLOSE and self.order[-2] != FXP_FSETSTAT:
            self.trouble.append('the date did not come right before the close')
        before(self, kind, rid, r)
    return dict(row, on_sftp=on_sftp)


def keepalive_without_answer(self, rid, count):
    self.send(bytes([CH_REQUEST]) + u32(self.peer) + st('keepalive@openssh.com') + b'\0')
    self.status(rid)


def password_expired(self, p):
    if b'keyboard-interactive' in p or p[0] == UA_INFO_RESPONSE:
        return Server.on_auth(self, p) if p[0] == UA_REQUEST else Server.on_login(self)
    self.send(bytes([UA_60]) + st('change it') + st(''))


# ---- feature 576

def slow_line(rate, piece, confirms=True):
    """quick until a file is opened for writing; from then on `piece` bytes are taken at a time, `rate` bytes a second"""
    row = transfer((), CHACHA)
    before, on_sftp = row['answers'][FXP_OPEN], row['on_sftp']

    def no_confirmation(self, kind, rid, r):
        if kind != FXP_WRITE:
            on_sftp(self, kind, rid, r)

    def on_open_file(self, rid, n):
        self.pace = n > 1
        before(self, rid, n)

    def read(self, n):
        while len(self.buf) < n:
            if getattr(self, 'pace', False):
                self.due = max(getattr(self, 'due', 0), time.time() - 0.3) + piece / rate
                time.sleep(max(0, self.due - time.time()))
            data = self.conn.recv(piece if getattr(self, 'pace', False) else 65536)
            if not data:
                raise Closed()
            self.buf += data
        out, self.buf = self.buf[:n], self.buf[n:]
        return out
    return dict(row, answers={FXP_OPEN: on_open_file}, read=read, on_sftp=on_sftp if confirms else no_confirmation, receive_buffer=1024)


def small_window_4k():
    """a server that takes 16 kB at first and then 1,000 bytes four times a second: one write waits for its room for seconds"""
    def read(self, n):
        while len(self.buf) < n:
            if getattr(self, 'grants', False):
                time.sleep(0.25)
                self.send(bytes([CH_ADJUST]) + u32(self.peer) + u32(1000))
                self.conn.settimeout(0.01)
            try:
                data = self.conn.recv(65536)
                if not data:
                    raise Closed()
                self.buf += data
            except TimeoutError:
                pass
            finally:
                self.conn.settimeout(20)
        out, self.buf = self.buf[:n], self.buf[n:]
        return out

    def on_open_file(self, rid, n):
        self.grants = True
        self.fxp(FXP_HANDLE, rid + st('h1xxxxxxxx'))
    return dict(transfer((), CHACHA, window=1 << 30), on_open=lambda self: self.confirm(16000), answers={FXP_OPEN: on_open_file}, read=read)


def first_confirmed_last():
    """a slow line, and the first write is confirmed behind all the others"""
    row = slow_line(40000, 4000)
    on_sftp = row['on_sftp']

    def other_order(self, kind, rid, r):
        if kind != FXP_WRITE:
            if kind == FXP_CLOSE and getattr(self, 'late', None):
                self.status(self.late)
            return on_sftp(self, kind, rid, r)
        if not getattr(self, 'late', None):
            self.late, self.status = rid, lambda *a: None
            on_sftp(self, kind, rid, r)
            del self.status
        else:
            on_sftp(self, kind, rid, r)
    return dict(row, on_sftp=other_order)


def slow_line_new_keys(rate, piece):
    """the keys are renewed at the second write: until that is over, no data follow those Windows has got"""
    row = slow_line(rate, piece)
    on_sftp = row['on_sftp']

    def renew(self, kind, rid, r):
        if kind == FXP_WRITE:
            self.writes = getattr(self, 'writes', 0) + 1
            if self.writes == 2:
                self.exchange()
        on_sftp(self, kind, rid, r)
    return dict(row, on_sftp=renew)


def rubbish_behind_name(self, rid, count):
    """a listing with one entry, and behind it 200,000 bytes that belong to nothing"""
    raw = rid + u32(1) + entry('a') + b'r' * 200000
    raw = bytes([FXP_NAME]) + raw
    raw = u32(len(raw)) + raw
    for i in range(0, len(raw), 1000):
        self.data(raw[i:i + 1000])
        time.sleep(0.25)


def slow_answer_4k(self, rid, count):
    """one answer of 32,000 bytes, four times 1,000 bytes a second"""
    if count > 1:
        return self.status(rid, 1)
    in_pieces(self, rid, 32000, 32, 0.25)


def slow_names_4k(self, rid, count):
    one = st('n' * 300) + st('') + u32(0)
    if count > 1:
        return self.status(rid, 1)
    in_pieces(self, rid, 0, 32, 0.25, FXP_NAME, u32(100) + one * 100)


def rubbish_behind(self, rid, count):
    """one byte of data, and behind it 3,000 that belong to nothing"""
    time.sleep(0.3)
    self.fxp(FXP_DATA, rid + st(b'x') + b'r' * 3000)


def nothing_in_parts(size, rate):
    """messages that carry nothing, each so long that its parts arrive one after another"""
    def answer(self, rid, count):
        send_body, raw = self.send_body, []

        def keep(body, length=None):
            raw.append(self.tx.seal(self.tx_seq, len(body), body))
            self.tx_seq += 1
        while True:
            self.send_body = keep
            self.send(bytes([IGNORE]) + st(b'i' * size))
            self.send_body = send_body
            data = raw.pop()
            for i in range(0, len(data), 100):
                self.conn.sendall(data[i:i + 100])
                time.sleep(100 / rate)
    return answer


# ---- feature 577: the computer sleeps

def computer_sleeps(self, seconds):
    """the client stands still while the clock goes on: that is what a sleep of the computer is for it"""
    kernel, native = ctypes.WinDLL('kernel32'), ctypes.WinDLL('ntdll')
    kernel.OpenProcess.restype = ctypes.c_void_p
    process = ctypes.c_void_p(kernel.OpenProcess(0x0800, False, self.client['pid'])) # PROCESS_SUSPEND_RESUME
    status = native.NtSuspendProcess(process) & 0xFFFFFFFF if process else 1
    if status != 0:
        kernel.CloseHandle(process)
        if status == 0xC000010A: # STATUS_PROCESS_IS_TERMINATING: it has given up already
            raise Closed()
        raise RuntimeError('the client could not be suspended: %x' % status)
    try:
        time.sleep(seconds)
    finally:
        native.NtResumeProcess(process)
        kernel.CloseHandle(process)


def sleeps_before(reply, at=1, times=1, asleep=3, awake=0.4):
    """the n-th request is answered late: silence, sleep, silence, and then `reply` (None = nothing ever comes)"""
    def answer(self, rid, count):
        if count == at:
            for _ in range(times):
                time.sleep(awake)
                computer_sleeps(self, asleep)
            time.sleep(awake if reply else 6)
            if not reply:
                raise Closed()
        reply(self, rid, count)
    return answer


def sleeps_behind_crumbs(self, rid, count):
    """one byte after 0.9 s, four times; then a sleep, and the rest of the file"""
    if count <= 4:
        time.sleep(0.9 if count < 4 else 0.6)
        self.fxp(FXP_DATA, rid + st(b'x'))
    elif count == 5:
        computer_sleeps(self, 3)
        time.sleep(0.2)
        self.fxp(FXP_DATA, rid + st(b'x' * 2000))
    else:
        self.status(rid, 1)


ROWS_577 = [
    # the time-out is 1 s: 0.4 s of silence, 3 s of sleep, 0.4 s of silence
    ('sleep-mkdir', 'mkdir:timeout=1000', sftp(FXP_MKDIR, sleeps_before(lambda self, rid, n: self.status(rid))), OK),
    ('sleep-read', 'read:timeout=1000', sftp(FXP_READ, sleeps_before(
        lambda self, rid, n: self.fxp(FXP_DATA, rid + st(b'x' * 500)) if n == 1 else self.status(rid, 1))), OK),
    ('sleep-upload', 'upload:timeout=1000', sftp(FXP_WRITE, sleeps_before(lambda self, rid, n: self.status(rid), at=5)), OK),
    # a dead connection still ends: with what was left of the time-out (second row: awake 0.4 s at a time, so in the third or fourth time)
    ('sleep-dead', 'mkdir:timeout=1000', sftp(FXP_MKDIR, sleeps_before(None)), 'timeout mkdir 3900 4700'),
    ('sleep-dead-again-and-again', 'mkdir:timeout=1000', sftp(FXP_MKDIR, sleeps_before(None, times=8, asleep=1.2, awake=0.4)), 'timeout mkdir 3200 6500'),
    # the stop comes 0.3 s after the sleep and has its 0.7 s
    # a sleep behind crumbs, with little time left before they end the wait (4 s): the answer still comes in time
    ('sleep-after-crumbs', 'read:timeout=1000', sftp(FXP_READ, sleeps_behind_crumbs), OK),
    ('sleep-stop', 'mkdir:timeout=2000:stop=3700', sftp(FXP_MKDIR, sleeps_before(None)), 'stopped mkdir 4200 4900'),
]

ROWS_576 = [
    # the time-out is 1 s. A healthy slow upload behind a quick download: many parts go out before the first answer is looked at
    ('upload-after-download', 'download-upload:timeout=1000', slow_line(200000, 4000), OK),
    ('upload-after-download-4k', 'download-upload:timeout=1000:up=36000', slow_line(4000, 1000), OK),
    # one long answer over a line of 4 kB/s
    ('slow-answer-4k', 'read:timeout=1000', sftp(FXP_READ, slow_answer_4k), OK),
    ('slow-answer-4k-ctr', 'read:timeout=1000', sftp(FXP_READ, slow_answer_4k, **CTRS), OK),
    ('slow-listing-answer-4k', 'readdir:timeout=1000', sftp(FXP_READDIR, slow_names_4k), 'ENTRIES 100'),
    # ... but parts of messages that carry nothing are no answer
    ('crumbs-nothing-in-parts', 'read:timeout=1000', sftp(FXP_READ, nothing_in_parts(3000, 1000)), 'timeout read 3500 11000'),
    ('crumbs-nothing-in-parts-mkdir', 'mkdir:timeout=1000', sftp(FXP_MKDIR, nothing_in_parts(3000, 1000)), 'timeout mkdir 3500 6000'),
    ('crumbs-rubbish-behind-data', 'read:timeout=1000', sftp(FXP_READ, rubbish_behind), 'timeout read 3500 6000'),
    ('upload-small-window-4k', 'upload:timeout=1000:up=40000', small_window_4k(), OK),
    ('upload-first-confirmed-last', 'download-upload:timeout=1000:up=300000', first_confirmed_last(), OK),
    ('upload-slow-new-keys', 'download-upload:timeout=1000:up=150000', slow_line_new_keys(20000, 1000), OK),
    ('crumbs-rubbish-behind-name', 'readdir:timeout=1000', sftp(FXP_READDIR, rubbish_behind_name), 'timeout readdir 3500 13000'),
    # a server that takes the data, slowly, and confirms none of them: four writes count, not all that are on their way
    ('crumbs-taken-not-confirmed', 'download-upload:timeout=1000', slow_line(40000, 4000, confirms=False), 'timeout upload 5000 11000'),
]

ROWS_575 = [
    ('readdir-name-with-slash', 'readdir', sftp(FXP_READDIR, names(4, entry('a'), entry('../other'), entry('b'), entry('/etc'))), 'ENTRIES 2'),
    ('readdir-name-with-slash-told', 'readdir', sftp(FXP_READDIR, names(2, entry('a'), entry('../other')), prints='LEFT OUT 1: ../other'), 'ENTRIES 1'),
    ('readdir-name-with-backslash', 'readdir', sftp(FXP_READDIR, names(1, entry('a\\b'))), 'ENTRIES 1'),
    ('endless-listing', 'readdir', sftp(FXP_READDIR, listing(10000, None)), 'late readdir'),
    ('endless-listing-empty-names', 'readdir', sftp(FXP_READDIR, listing(20000, None, 0)), 'late readdir'),
    ('endless-not-a-million', 'readdir', sftp(FXP_READDIR, listing(10000, 1000000, 8)), 'ENTRIES 1000000'),
    # the time-out is 1 s: crumbs end the wait after four of them
    ('crumbs-read', 'read:timeout=1000', sftp(FXP_READ, small_parts(1, 0.3)), 'timeout read 3500 6000'),
    # a quick beginning (30 kB) pays for four of them, not for hours
    ('crumbs-after-much', 'read:timeout=1000', sftp(FXP_READ, lambda self, rid, n: small_parts(*((30000, 0) if n < 3 else (1, 0.3)))(self, rid, n)),
     'timeout read 7000 13000'),
    ('crumbs-readdir', 'readdir:timeout=1000', sftp(FXP_READDIR, lambda self, rid, n: (time.sleep(0.8), listing(1, None)(self, rid, n))),
     'timeout readdir 3500 6000'),
    ('crumbs-answer', 'mkdir:timeout=1000', sftp(FXP_MKDIR, in_crumbs('no' * 200, 0.3)), 'timeout mkdir 3500 6000'),
    ('crumbs-write', 'upload:timeout=1000', dict(on_open=lambda self: self.confirm(50000), answers={FXP_WRITE: crumbs_of_window}),
     'timeout upload 7000 10000'), # (the first write is taken: that pays for the first four)
    ('crumbs-handshake', 'handshake:timeout=1000', dict(send_body=slow_kexinit), 'timeout handshake 900 2000'),
    ('slow-line-4k', 'read:timeout=1000', sftp(FXP_READ, small_parts(1000, 0.25, 36)), OK),
    # ... and so does a folder with many entries: ten seconds of waiting in parts of a second
    ('slow-listing', 'readdir:timeout=1000', sftp(FXP_READDIR, lambda self, rid, n: (time.sleep(0.5), listing(50, 1000, 8)(self, rid, n))), 'ENTRIES 1000'),
    ('upload-date', 'upload:time', with_date(), OK),
    ('upload-date-refused', 'upload:time', dict(with_date(refuse=True), prints='TIME refused'), OK),
    ('upload-date-no-answer', 'upload:time', with_date(silent=True), OK),
    # a healthy slow line: most of the answers come while the close is waited for
    ('upload-slow-close', 'upload:timeout=1000', dict(transfer((), CHACHA, pause=0.6, every=1, first=20), slow_reader=False), OK),
    ('open-now', 'read:now', dict(sftp(FXP_STAT, lambda self, rid, n: self.fxp(FXP_ATTRS, rid + ATTRS)), prints='NOW 15 1234 0'), OK),
    ('open-now-refused', 'read:now', dict(sftp(FXP_STAT, lambda self, rid, n: self.status(rid, 2)), prints='NOW 0 0 0'), OK),
    ('open-now-answered-ok', 'read:now', dict(prints='NOW 0 0 0'), OK),
    ('open-now-short', 'read:now', dict(sftp(FXP_STAT, lambda self, rid, n: self.fxp(FXP_ATTRS, rid + u32(15))), prints='NOW 0 0 0'), OK),
    ('open-now-silent', 'read:now', dict(sftp(FXP_STAT, lambda self, rid, n: None), prints='NOW 0 0 0'), OK),
    ('open-now-late', 'read:now', dict(answers={FXP_STAT: lambda self, rid, n: setattr(self, 'late', rid), FXP_OPEN: lambda self, rid, n: (
        self.fxp(FXP_HANDLE, rid + st('h1')), self.fxp(FXP_ATTRS, self.late + ATTRS))}, prints='NOW 0 0 0'), OK),
    ('open-now-no-file', 'read:now', dict(answers={FXP_STAT: lambda self, rid, n: self.status(rid, 2), FXP_OPEN: lambda self, rid, n: self.status(rid, 2)}), 'fail open'),
    ('password-expired', 'login', dict(on_auth=password_expired, prints='EXPIRED'), 'fail login -18'),
    ('password-expired-questions', 'login-questions', dict(on_auth=password_expired, prints='EXPIRED'), OK),
    ('keepalive-without-answer', 'mkdir-twice', sftp(FXP_MKDIR, keepalive_without_answer, no_replies=True), OK),
    ('renewal-by-client', 'download:rekey-data=300000', transfer((), CHACHA), OK),
    ('renewal-by-client-upload', 'upload:rekey-data=300000', transfer((), CTR), OK),
    ('kex-word-empty', 'stat', dict(kex_prefix=','), OK),
    ('kex-word-cut', 'stat', dict(kex_prefix='kex-strict-s,'), OK),
    ('kex-strict-word-in-renewal', 'mkdir-twice', dict(answers={FXP_MKDIR: lambda self, rid, n: (
        setattr(self, 'kex_prefix', 'kex-strict-s-v00@openssh.com,'), rekey_then_status(self, rid, n))}), OK),
    ('auth-list-other-words', 'list', dict(methods='notpassword,publickeys,x-keyboard-interactive'), 'fail login'),
    ('key-halves-right', 'key-halves-right', {}, OK),
    ('key-halves-outside', 'key-halves-outside', {}, 'fail login -52'),
    ('key-halves-inside', 'key-halves-inside', {}, 'fail login -52'),
    ('key-halves-behind', 'key-halves-behind', {}, 'fail login -52'),
    ('key-halves-both', 'key-halves-both', {}, 'fail login -52'),
    ('key-costly', 'key-costly', {}, 'fail login -16'),
]
# OpenSSL leaves the private numbers of PKCS#8 and of the classic form in its own blocks: the plug-in has them wiped
ROWS_575 += [('key-secret-' + kind, 'key-' + kind + more, dict(secret='key-' + kind), OK)
             for kind, more in (('rsa-enc', ''), ('ec-enc', ''), ('rsa-p8-enc', ':wipes'), ('ec-p8-enc', ':wipes'), ('rsa-pem-enc', ':wipes'))]

ROWS = [
    # name, client operation, options, expected
    ('rekey-half-packet-chacha', 'mkdir', dict(answers={FXP_MKDIR: rekey_with_half_packet}), OK),
    ('rekey-half-packet-ctr', 'mkdir', dict(CTRS, answers={FXP_MKDIR: rekey_with_half_packet}), OK),
    ('rekey-slow-chacha-4', 'mkdir', slow_rekey(CHACHA, CHACHA, 4), OK),
    ('rekey-slow-chacha-40', 'mkdir', slow_rekey(CHACHA, CHACHA, 40), OK),
    ('rekey-slow-ctr-4', 'mkdir', slow_rekey(CTR, CTR, 4), OK),
    ('rekey-slow-ctr-40', 'mkdir', slow_rekey(CTR, CTR, 40), OK),
    ('rekey-slow-chacha-to-ctr', 'mkdir', slow_rekey(CHACHA, CTR, 40), OK),
    ('rekey-slow-ctr-to-chacha', 'mkdir', slow_rekey(CTR, CHACHA, 40), OK),
    ('rekey-slow-group14', 'mkdir', slow_rekey(CTR, CTR, 40, kex=G14), OK),
    ('rekey-slow-gex', 'mkdir', slow_rekey(CHACHA, CHACHA, 40, kex=GEX), OK),
    ('upload', 'upload', transfer((), CHACHA), OK),
    ('download', 'download', transfer((), CHACHA), OK),
    ('upload-rekey-chacha', 'upload', transfer((1, 9), CHACHA), OK),
    ('upload-rekey-ctr', 'upload', transfer((1, 9), CTR), OK),
    ('upload-rekey-group14', 'upload', transfer((2,), CTR, kex=G14), OK),
    ('upload-rekey-gex', 'upload', transfer((2,), CHACHA, kex=GEX), OK),
    ('upload-rekey-chacha-to-ctr-1', 'upload', transfer((1,), CHACHA, CTR), OK),
    ('upload-rekey-chacha-to-ctr-2', 'upload', transfer((2,), CHACHA, CTR), OK),
    ('upload-rekey-chacha-to-ctr-9', 'upload', transfer((9,), CHACHA, CTR), OK),
    ('upload-rekey-ctr-to-chacha', 'upload', transfer((2,), CTR, CHACHA), OK),
    ('upload-stderr', 'upload', transfer((), CHACHA, noise=stderr_text), OK),
    ('upload-global-request', 'upload', transfer((), CHACHA, noise=global_request), OK),
    ('upload-channel-request', 'upload', transfer((), CTR, noise=channel_request), OK),
    ('upload-rekey-stderr', 'upload', transfer((1, 9), CHACHA, noise=stderr_text), OK),
    ('upload-rekey-global-request', 'upload', transfer((1, 9), CTR, noise=global_request), OK),
    ('upload-rekey-channel-request', 'upload', transfer((1, 9), CHACHA, noise=channel_request), OK),
    ('upload-small-window', 'upload', transfer((), CHACHA, window=100000), OK),
    ('upload-small-window-rekey', 'upload', transfer((5, 11, 20, 27), CHACHA, window=100000), OK),
    ('upload-small-window-rekey-ctr', 'upload', transfer((7, 14, 20, 29), CTR, window=70000), OK),
    ('upload-keepalive', 'upload:ka=1', transfer((), CTR, noise=channel_request, pause=0.4), OK),
    ('upload-keepalive-rekey', 'upload:ka=1', transfer((6, 15), CHACHA, pause=0.4), OK),
    ('download-keepalive', 'download:ka=1', transfer((6, 15), CHACHA, pause=0.4), OK),
    ('mkdir-keepalive-silent', 'mkdir:ka=1', dict(on_sftp=silent_server), 'timeout mkdir'),
    # keepalive every 2 s, time-out 4 s: only the time-out may end a wait, and it always has to
    ('ka-slow-answer', 'mkdir:ka=2', sftp(FXP_MKDIR, slow_answer(3)), OK),
    ('ka-slow-answer-ctr', 'mkdir:ka=2', sftp(FXP_MKDIR, slow_answer(3), **CTRS), OK),
    ('ka-slow-answer-busy', 'mkdir:ka=2', sftp(FXP_MKDIR, busy_answer(3, request_failure)), OK),
    ('ka-slow-answer-read-limit', 'stat:ka=2', sftp(FXP_LSTAT, busy_answer(
        3, request_failure, lambda self, rid: self.fxp(FXP_ATTRS, rid + ATTRS))), OK),
    ('ka-silent', 'mkdir:ka=2', sftp(FXP_MKDIR, busy_answer(6.5, lambda self: None, None)), 'timeout mkdir'),
    ('ka-no-answer-replies', 'mkdir:ka=2', sftp(FXP_MKDIR, busy_answer(6.5, request_failure, None)), 'timeout mkdir'),
    ('ka-no-answer-ignore', 'mkdir:ka=2', sftp(FXP_MKDIR, busy_answer(6.5, ignored, None)), 'timeout mkdir'),
    ('ka-no-answer-stderr', 'mkdir:ka=2', sftp(FXP_MKDIR, busy_answer(6.5, stderr_text, None)), 'timeout mkdir'),
    ('ka-upload-stopped', 'upload:ka=2', dict(slow_reader=True, on_sftp=stops_reading(stderr_text)), 'timeout upload'),
    ('ka-upload-stopped-ignore', 'upload:ka=2', dict(CTRS, slow_reader=True, on_sftp=stops_reading(ignored)),
     'timeout upload'),
    ('ka-upload-stopped-global-request', 'upload:ka=2', dict(slow_reader=True, on_sftp=stops_reading(global_request)),
     'timeout upload'),
    ('no-ka-upload-stopped', 'upload', dict(slow_reader=True, on_sftp=stops_reading(stderr_text)), 'timeout upload'),
    ('ka-upload-slow', 'upload:ka=2', transfer((), CHACHA, pause=0.9), OK),
    ('ka-download-slow', 'download:ka=2', transfer((), CHACHA, pause=0.9), OK),
    ('ka-read-trickle', 'read:ka=2', sftp(FXP_READ, trickle), OK),
    ('ka-read-in-messages', 'read:ka=2', sftp(FXP_READ, data_in_messages), OK),
    ('ka-upload-drained-slowly', 'upload:ka=2', drained_slowly(), OK),
    ('ka-rekey-within-keepalive', 'mkdir:ka=2:late', sftp(FXP_MKDIR, rekey_within_keepalive), OK),
    ('ka-rekey-within-keepalive-ctr', 'mkdir:ka=2:late', sftp(FXP_MKDIR, rekey_within_keepalive, **CTRS), OK),
    ('ka-very-long-interval', 'mkdir:ka=3000000', sftp(FXP_MKDIR, busy_answer(6.5, ignored, None)), 'timeout mkdir'),
    ('ka-disconnect', 'mkdir:ka=60', sftp(FXP_MKDIR, trickle_after), OK),
    ('no-ka-disconnect', 'mkdir', sftp(FXP_MKDIR, trickle_after), OK),
    ('ka-read-trickle-ctr', 'read:ka=2', sftp(FXP_READ, trickle, **CTRS), OK),
    ('upload-silent-global-request', 'upload', transfer((), CHACHA, noise=silent_after(global_request)), 'late upload'),
    ('upload-silent-stderr', 'upload', transfer((), CHACHA, noise=silent_after(stderr_text)), 'late upload'),
    ('upload-silent-channel-request', 'upload', transfer((), CTR, noise=silent_after(channel_request)), 'late upload'),
    ('upload-reset-global-request', 'upload', transfer((), CHACHA, noise=reset_after(global_request)), 'fail upload -13'),
    ('download-channel-request', 'download', transfer((3,), CHACHA, noise=channel_request), OK),
    ('download-rekey-chacha', 'download', transfer((1, 9), CHACHA), OK),
    ('download-rekey-ctr', 'download', transfer((1, 9), CTR), OK),
    ('download-rekey-chacha-to-ctr', 'download', transfer((3,), CHACHA, CTR), OK),
    ('first-kex-slow', 'mkdir', dict(send_body=send_body_in_two, cut=40), OK),
    ('good-list', 'list', {}, OK),
    ('good-kbdint', 'kbdint', {}, OK),
    ('good-key-rsa', 'key', {}, OK),
    ('good-key-ecdsa', 'key-ec', {}, OK),
    ('good-key-sig-algs', 'key', early(msg(bytes([EXT_INFO]), u32(1), st(ALGS), st('rsa-sha2-256,rsa-sha2-512'))),
     OK),
    ('good-ctr', 'readdir', CTRS, OK),
    ('good-group14', 'stat', dict(kex=G14), OK),
    ('good-gex', 'stat', dict(kex=GEX), OK),
    ('good-readdir', 'readdir', {}, OK),
    ('good-read', 'read', {}, OK),
    ('good-readlink', 'readlink', {}, OK),
    ('good-realpath', 'realpath', {}, OK),
    ('good-symlink', 'symlink', {}, OK),
    ('good-mkdir', 'mkdir', {}, OK),
    ('good-rename', 'rename', dict(on_init=lambda self: self.fxp(
        FXP_VERSION, u32(3) + st('posix-rename@openssh.com') + st('1'))), OK),
    ('mixed-chacha-to-server', 'readdir', dict(c2s=CHACHA, s2c=CTR), OK),
    ('mixed-chacha-to-client', 'readdir', dict(c2s=CTR, s2c=CHACHA), OK),
    ('rekey-chacha-to-ctr', 'mkdir', sftp(FXP_MKDIR, rekey_then_status), OK),
    ('rekey-ctr-to-chacha', 'mkdir', sftp(FXP_MKDIR, rekey_then_status, **CTRS), OK),

    # packet lengths after NEWKEYS: nothing here is authenticated yet when it is used
    ('chacha-length-fffffff0', 'login', raw(b'J' * 64, BIG), 'fail handshake'),
    ('chacha-length-ffffffff', 'login', raw(b'J' * 64, 0xFFFFFFFF), 'fail handshake'),
    ('chacha-length-ffffffec', 'login', raw(b'J' * 64, 0xFFFFFFEC), 'fail handshake'),
    ('chacha-length-0', 'login', raw(b''), 'fail handshake'),
    ('chacha-length-1', 'login', raw(b'\0'), 'fail handshake'),
    ('chacha-length-2', 'login', raw(b'\0\x06'), 'fail handshake'),
    ('chacha-length-3', 'login', raw(b'\1\x06P'), 'fail handshake'),
    ('chacha-empty-payload', 'login', raw(b'\x07' + b'P' * 7), 'fail handshake'),
    ('chacha-padding-too-long', 'login', raw(b'\xff\x06' + b'P' * 14), 'fail handshake'),
    ('chacha-bad-tag', 'login', dict(on_service=lambda self: self.conn.sendall(
        ChaCha.stream(self.tx.header, self.tx_seq, 0, u32(16)) + b'J' * 32)), 'fail handshake'),
    ('ctr-length-fffffff0', 'login', dict(CTRS, **raw(b'J' * 60, BIG)), 'fail handshake'),
    ('ctr-length-1', 'login', dict(CTRS, **raw(b'\0' + b'J' * 11, 1)), 'fail handshake'),
    ('ctr-length-4', 'login', dict(CTRS, **raw(b'\3' + b'J' * 11, 4)), 'fail handshake'),
    ('ctr-length-13', 'login', dict(CTRS, **raw(b'\4' + b'J' * 12)), 'fail handshake'),
    ('ctr-length-40', 'login', dict(CTRS, **raw(b'\4' + b'J' * 39)), 'fail handshake'),
    ('ctr-empty-payload', 'login', dict(CTRS, **raw(b'\x1b' + b'P' * 27)), 'fail handshake'),
    ('plain-empty-payload', 'handshake', dict(exchange=lambda self: (
        self.send_body(b'\x0b' + b'P' * 11), self.recv(), self.recv())), 'fail handshake'),

    # key exchange
    ('kex-strict-name-of-the-client', 'handshake', dict(kex_prefix='kex-strict-c-v00@openssh.com,'), SOUND),
    ('dh-f-0', 'handshake', dict(kex=G14, dh_f=0, dh_k=0), 'fail handshake'),
    ('dh-f-1', 'handshake', dict(kex=G14, dh_f=1, dh_k=1), 'fail handshake'),
    ('dh-f-p', 'handshake', dict(kex=G14, dh_f=P14, dh_k=0), 'fail handshake'),
    ('dh-f-p-plus-1', 'handshake', dict(kex=G14, dh_f=P14 + 1, dh_k=1), 'fail handshake'),
    ('gex-f-1', 'handshake', dict(kex=GEX, dh_f=1, dh_k=1), 'fail handshake'),
    ('gex-p-1024-bits', 'handshake', dict(kex=GEX, gex=(P2, 2)), 'fail handshake'),
    ('gex-p-0', 'handshake', dict(kex=GEX, gex=(0, 2), dh_f=1, dh_k=1), 'fail handshake'),
    ('ecdsa-r-too-long', 'handshake', dict(make_signature=lambda self, r, s: st(b'\x11' * 200) + mpint(s)),
     'fail handshake'),
    ('ecdsa-s-too-long', 'handshake', dict(make_signature=lambda self, r, s: mpint(r) + st(b'\x11' * 200)),
     'fail handshake'),
    ('ecdsa-signature-empty', 'handshake', dict(make_signature=lambda self, r, s: b''), 'fail handshake'),
    ('ecdsa-r-false-length', 'handshake', dict(make_signature=lambda self, r, s: u32(BIG) + b'1234'),
     'fail handshake'),
    ('host-key-short', 'handshake', dict(host_key_blob=st('ecdsa-sha2-nistp256')), 'fail handshake'),
    ('host-key-false-length', 'handshake', dict(host_key_blob=st('ecdsa-sha2-nistp256') + u32(BIG)),
     'fail handshake'),
    ('host-key-point-short', 'handshake', dict(host_key_blob=st('ecdsa-sha2-nistp256') + st('nistp256') +
                                               st(b'\4' + b'1' * 9)), 'fail handshake'),
    ('host-key-point-long', 'handshake', dict(host_key_blob=st('ecdsa-sha2-nistp256') + st('nistp256') +
                                              st(b'\4' + b'1' * 400)), 'fail handshake'),
    ('kex-reply-cut', 'handshake', dict(kex_reply=lambda self, reply: reply[:150]), 'fail handshake'),
    ('kex-reply-only-type', 'handshake', dict(kex_reply=lambda self, reply: reply[:1]), 'fail handshake'),
    ('kex-point-short', 'handshake', dict(kex_reply=lambda self, reply: reply[:1] + st(b'k') + st(b'\4' * 3) +
                                          st(b's')), 'fail handshake'),

    # login
    ('service-accept-short', 'login', dict(on_service=lambda self: self.send_body(
        b'\x20\x06\0\0\0\x0c' + b'ssh-userauth'.ljust(33, b'P')[:33])), 'fail handshake'),
    ('service-accept-other', 'login', dict(service_accept=st('ssh-userautX')), 'fail handshake'),
    ('service-accept-false-length', 'login', dict(service_accept=u32(BIG) + b'ssh-userauth'), 'fail handshake'),
    ('ext-info-count', 'login', early(msg(bytes([EXT_INFO]), u32(0xFFFFFFFF))), SOUND),
    ('ext-info-false-length', 'login', early(msg(bytes([EXT_INFO]), u32(1), u32(BIG), b'abc')), SOUND),
    ('ext-info-short', 'login', early(msg(bytes([EXT_INFO]))), SOUND),
    ('ext-info-twice', 'login', early(lambda self: [msg(bytes([EXT_INFO]), u32(2), st(ALGS), st('rsa-sha2-256'),
                                                        st(ALGS), st('rsa-sha2-512'))(self) for _ in range(2)]), OK),
    ('sig-algs-repeated', 'key', early(msg(bytes([EXT_INFO]), u32(1), st(ALGS),
                                           st(','.join(['rsa-sha2-512'] * 300)))), OK),
    ('sig-algs-unknown', 'key', early(msg(bytes([EXT_INFO]), u32(1), st(ALGS), st('nothing-we-know'))),
     'fail login'),
    ('banner-false-length', 'login', early(msg(bytes([UA_BANNER]), u32(BIG), b'hello')), SOUND),
    ('banner-short', 'login', early(msg(bytes([UA_BANNER]))), SOUND),
    ('auth-list-false-length', 'list', dict(on_auth=msg(bytes([UA_FAILURE]), u32(BIG), b'password')),
     'fail login'),
    ('auth-list-short', 'list', dict(on_auth=msg(bytes([UA_FAILURE]))), 'fail login'),
    ('kbdint-prompt-count', 'kbdint', dict(on_kbdint=msg(bytes([UA_60]), st(''), st(''), st(''), u32(0xFFFFFFFF))),
     'fail login'),
    ('kbdint-false-length', 'kbdint', dict(on_kbdint=msg(bytes([UA_60]), st(''), st(''), st(''), u32(1), u32(BIG),
                                                         b'abc')), 'fail login'),
    ('kbdint-short', 'kbdint', dict(on_kbdint=msg(bytes([UA_60]))), 'fail login'),
    ('password-change-short', 'login', dict(on_login=msg(bytes([UA_60]))), 'fail login'),
    ('password-change', 'login', dict(on_login=msg(bytes([UA_60]), st('change it'), st(''))), 'fail login -18'),
    ('pk-ok-short', 'key', dict(on_probe=msg(bytes([UA_60]))), SOUND),

    # messages of the connection
    ('disconnect-false-length', 'stat', on_channel(msg(bytes([DISCONNECT]), u32(2), u32(BIG), b'bye')),
     'fail sftp'),
    ('disconnect-short', 'stat', on_channel(msg(bytes([DISCONNECT]))), 'fail sftp'),
    ('debug-false-length', 'stat', on_channel(msg(bytes([DEBUG]), b'\1', u32(BIG), b'abc')), SOUND),
    ('debug-short', 'stat', on_channel(msg(bytes([DEBUG]))), SOUND),
    ('global-request-short', 'stat', on_channel(msg(bytes([GLOBAL_REQUEST]))), SOUND),
    ('global-request-false-length', 'stat', on_channel(msg(bytes([GLOBAL_REQUEST]), u32(BIG))), SOUND),

    # the channel
    ('channel-confirm-short', 'stat', dict(on_open=lambda self: self.send(bytes([CH_CONFIRM]) + u32(self.peer) +
                                                                          u32(7))), 'fail sftp'),
    ('channel-packet-size-0', 'stat', dict(on_open=lambda self: self.confirm(packet=0)), 'fail sftp'),
    ('channel-failure-short', 'stat', dict(on_open=lambda self: self.send(bytes([CH_FAILURE]) + u32(self.peer))),
     'fail sftp'),
    ('channel-failure', 'stat', dict(on_open=lambda self: self.send(bytes([CH_FAILURE]) + u32(self.peer) + u32(1) +
                                                                    st('no') + st(''))), 'fail sftp'),
    ('exit-signal-twice', 'stat', on_channel(lambda self: [exit_signal(self, 'TERM') for _ in range(3)]), OK),
    ('exit-signal-false-length', 'stat', on_channel(lambda self: exit_signal(self, b'TERM', BIG)), SOUND),
    ('exit-signal-ffffffff', 'stat', on_channel(lambda self: exit_signal(self, b'TERM', 0xFFFFFFFF)), SOUND),
    ('channel-request-short', 'stat', on_channel(lambda self: self.send(bytes([CH_REQUEST]) + u32(self.peer))),
     SOUND),
    ('channel-request-false-length', 'stat', on_channel(lambda self: self.send(
        bytes([CH_REQUEST]) + u32(self.peer) + u32(BIG) + b'exit-status')), SOUND),
    ('exit-status-short', 'stat', on_channel(lambda self: self.send(
        bytes([CH_REQUEST]) + u32(self.peer) + st('exit-status') + b'\0')), SOUND),
    ('extended-data-short', 'stat', on_channel(lambda self: self.send(bytes([CH_EXT_DATA]) + u32(self.peer))),
     SOUND),
    ('extended-data-false-length', 'stat', on_channel(lambda self: self.send(
        bytes([CH_EXT_DATA]) + u32(self.peer) + u32(1) + u32(BIG) + b'abc')), SOUND),
    ('extended-data', 'stat', on_channel(lambda self: self.send(
        bytes([CH_EXT_DATA]) + u32(self.peer) + u32(1) + st('a warning'))), OK),
    ('channel-data-short', 'stat', on_channel(lambda self: self.send(bytes([CH_DATA]) + u32(self.peer))), SOUND),
    ('channel-data-false-length', 'stat', on_channel(lambda self: self.send(
        bytes([CH_DATA]) + u32(self.peer) + u32(BIG) + b'abc')), SOUND),
    ('window-adjust-short', 'stat', on_channel(lambda self: self.send(bytes([CH_ADJUST]) + u32(self.peer))), SOUND),
    ('eof-short', 'stat', on_channel(msg(bytes([CH_EOF]))), SOUND),
    ('close-short', 'stat', on_channel(msg(bytes([CH_CLOSE]))), SOUND),
    ('foreign-channel-open', 'stat', on_channel(msg(bytes([CH_OPEN]), st('x11'), u32(1), u32(1 << 20), u32(32768),
                                                    st('h'), u32(1))), OK),
    ('foreign-channel-open-short', 'stat', on_channel(msg(bytes([CH_OPEN]), u32(BIG))), SOUND),

    # SFTP
    ('version-short', 'stat', dict(on_init=lambda self: self.fxp(FXP_VERSION, b'\0')), 'fail sftp'),
    ('version-extension-false-length', 'stat', dict(on_init=lambda self: self.fxp(
        FXP_VERSION, u32(3) + u32(BIG) + b'abc')), 'fail sftp'),
    ('sftp-length-4g', 'stat', sftp(FXP_LSTAT, lambda self, rid, n: self.fxp(FXP_ATTRS, rid + ATTRS, 0xFFFFFFFF)),
     'fail stat'),
    ('sftp-length-0', 'stat', sftp(FXP_LSTAT, lambda self, rid, n: self.data(u32(0) + b'\x69' + rid)),
     'fail stat'),
    ('sftp-length-4', 'stat', sftp(FXP_LSTAT, lambda self, rid, n: self.fxp(FXP_ATTRS, rid[:3])), 'fail stat -13'),
    ('sftp-length-0-short', 'stat', sftp(FXP_LSTAT, lambda self, rid, n: self.data(u32(0) + b'abc')), 'fail stat -13'),
    ('sftp-end-in-header', 'stat', sftp(FXP_LSTAT, lambda self, rid, n: drop(self, u32(37) + b'\x69')),
     'fail stat'),
    ('sftp-end-in-body', 'stat', sftp(FXP_LSTAT, lambda self, rid, n: drop(self, u32(37) + b'\x69' + rid + b'\0\0')),
     'fail stat'),
    ('sftp-eof-in-header', 'stat', sftp(FXP_LSTAT, end_of_channel(CH_EOF, u32(37) + b'\x69')), 'fail stat'),
    ('sftp-eof-in-body', 'stat', sftp(FXP_LSTAT, end_of_channel(CH_EOF, u32(37) + b'\x69' + bytes(20))), 'fail stat'),
    ('sftp-eof-only', 'stat', sftp(FXP_LSTAT, end_of_channel(CH_EOF, b'')), 'fail stat'),
    ('sftp-close-in-header', 'stat', sftp(FXP_LSTAT, end_of_channel(CH_CLOSE, u32(37) + b'\x69')), 'fail stat'),
    ('sftp-close-in-body', 'stat', sftp(FXP_LSTAT, end_of_channel(CH_CLOSE, u32(37) + b'\x69' + bytes(20))),
     'fail stat'),
    ('stat-attributes-short', 'stat', sftp(FXP_LSTAT, lambda self, rid, n: self.fxp(FXP_ATTRS, rid + u32(15))),
     'fail stat'),
    ('stat-status-short', 'stat', sftp(FXP_LSTAT, lambda self, rid, n: self.fxp(FXP_STATUS, rid)), 'fail stat'),
    ('stat-only-id', 'stat', sftp(FXP_LSTAT, lambda self, rid, n: self.fxp(FXP_ATTRS, rid)), 'fail stat'),
    ('handle-short', 'read', sftp(FXP_OPEN, lambda self, rid, n: self.fxp(FXP_HANDLE, rid)), 'fail open'),
    ('handle-false-length', 'read', sftp(FXP_OPEN, lambda self, rid, n: self.fxp(FXP_HANDLE, rid + u32(BIG) + b'h')),
     'fail open'),
    ('handle-longer-than-packet', 'read', sftp(FXP_OPEN, lambda self, rid, n: self.fxp(
        FXP_HANDLE, rid + u32(200) + b'h')), 'fail open'),
    # CVE-2026-66032 of the library before 573: "OK" is no answer to an open, whatever follows it (feature 476)
    *[('%s-answered-ok%s' % (name, suffix), step, sftp(kind, answer), 'fail ' + place)
      for name, step, kind, place in (('open', 'read', FXP_OPEN, 'open'), ('opendir', 'readdir', FXP_OPENDIR, 'opendir'))
      for suffix, answer in (('', lambda self, rid, n: self.status(rid)),
                             ('-and-a-bad-length', lambda self, rid, n: (self.status(rid), self.data(u32(BIG) + b'\x66'))),
                             ('-and-the-end', lambda self, rid, n: (self.status(rid), drop(self))))],
    ('read-more-than-asked', 'read', sftp(FXP_READ, lambda self, rid, n: self.fxp(
        FXP_DATA, rid + st(b'x' * 200000))), 'fail read'),
    ('read-false-length', 'read', sftp(FXP_READ, lambda self, rid, n: self.fxp(FXP_DATA, rid + u32(900) + b'abc')),
     'fail read'),
    ('read-empty-data', 'read', sftp(FXP_READ, lambda self, rid, n: self.fxp(FXP_DATA, rid + u32(0))), SOUND),
    ('read-short', 'read', sftp(FXP_READ, lambda self, rid, n: self.fxp(FXP_DATA, rid)), 'fail read'),
    ('read-status-short', 'read', sftp(FXP_READ, lambda self, rid, n: self.fxp(FXP_STATUS, rid)), 'fail read'),
    ('readdir-count', 'readdir', sftp(FXP_READDIR, names(0xFFFFFFFF, entry('a'))), 'fail readdir'),
    ('readdir-count-0', 'readdir', sftp(FXP_READDIR, names(0)), SOUND),
    # an entry without a name is none; a name that does not fit, or is cut by a zero, is never shown in part (feature 573)
    ('readdir-name-empty', 'readdir', sftp(FXP_READDIR, names(3, entry('a'), entry(''), entry('b'))), 'ENTRIES 2'),
    ('readdir-name-not-utf8', 'readdir', sftp(FXP_READDIR, names(1, st(b'\xff\xfe') + st('l') + ATTRS)), 'ENTRIES 1'),
    ('readdir-name-too-long', 'readdir', sftp(FXP_READDIR, names(2, entry('a'), entry('b' * 5000))), 'fail readdir'),
    ('readdir-name-with-zero', 'readdir', sftp(FXP_READDIR, names(2, entry('a'), entry('b\0c'))), 'fail readdir'),
    ('readdir-short', 'readdir', sftp(FXP_READDIR, lambda self, rid, n: self.fxp(FXP_NAME, rid)), 'fail readdir'),
    ('readdir-name-false-length', 'readdir', sftp(FXP_READDIR, names(1, u32(BIG) + b'abc')), 'fail readdir'),
    ('readdir-long-name-false-length', 'readdir', sftp(FXP_READDIR, names(1, st('a') + u32(BIG))), 'fail readdir'),
    ('readdir-attributes-short', 'readdir', sftp(FXP_READDIR, names(1, st('a') + st('a') + u32(15))),
     'fail readdir'),
    ('readdir-length-4g', 'readdir', sftp(FXP_READDIR, names(1, entry('a'), length=0xFFFFFFF7)), 'fail readdir'),
    ('readlink-length-900', 'readlink', sftp(FXP_READLINK, link(900)), 'fail readlink'),
    ('readlink-length-one-more', 'readlink', sftp(FXP_READLINK, link(8)), 'fail readlink'),
    ('readlink-length-fffffff0', 'readlink', sftp(FXP_READLINK, link(BIG)), 'fail readlink'),
    ('readlink-exact', 'readlink', sftp(FXP_READLINK, link(7)), OK),
    ('readlink-no-name', 'readlink', sftp(FXP_READLINK, lambda self, rid, n: self.fxp(FXP_NAME, rid + u32(1))),
     'fail readlink'),
    ('readlink-count-0', 'readlink', sftp(FXP_READLINK, lambda self, rid, n: self.fxp(FXP_NAME, rid + u32(0))),
     'fail readlink'),
    ('realpath-length-900', 'realpath', sftp(FXP_REALPATH, link(900)), 'fail realpath'),
    ('symlink-name-reply', 'symlink', sftp(FXP_SYMLINK, link(7)), 'fail symlink'),
    ('mkdir-drop-during-write', 'mkdir', dict(on_open=lambda self: self.confirm(window=9),
                                              on_init=end_during_write(drop)), 'fail mkdir'),
    ('mkdir-close-during-write', 'mkdir', dict(on_open=lambda self: self.confirm(window=9), on_init=end_during_write(
        lambda self: self.send(bytes([CH_CLOSE]) + u32(self.peer)))), 'late mkdir'),
    ('mkdir-status-short', 'mkdir', sftp(FXP_MKDIR, lambda self, rid, n: self.fxp(FXP_STATUS, rid)), 'fail mkdir'),
    ('mkdir-status-message-false-length', 'mkdir', sftp(FXP_MKDIR, lambda self, rid, n: self.fxp(
        FXP_STATUS, rid + u32(4) + u32(BIG))), 'fail mkdir'),
] + [(name, name, {}, 'fail login') for name in KEY_FILES if not name.startswith(('key-halves', 'key-costly'))]


# ---- ETM and the other MACs (feature 564): every row names the MACs of the server

ISSUE = ','.join((E256, E512, UMAC))            # GitHub issue #46: exactly what that server offers
ALL_MACS = ','.join((E512, E256, SHA512, SHA256))
CE256, CE512 = CTR + '|' + E256, CTR + '|' + E512
STRICT = dict(strict=True, kex_prefix='kex-strict-s-v00@openssh.com,')
OTHER_KEX = 'diffie-hellman-group1-sha1,diffie-hellman-group14-sha1,sntrup761x25519-sha512'
NO_KEX = 'The server offers no key exchange method this program supports'
NO_HOST_KEY = 'The server offers no host key type this program supports'
NO_CIPHER = 'The server offers no cipher this program supports'
NO_MAC = 'The server offers no message authentication code (MAC) this program supports'
NO_COMPRESSION = 'The server offers no compression method this program supports'


def both(cipher, **more):
    return dict(c2s=cipher, s2c=cipher, **more)


def etm_packet(cipher, length, size, padding=4):
    """answers the service request with `size` bytes, this length in front of them and a right MAC"""
    body = (bytes([padding, IGNORE]) + b'z' * size)[:size]
    return both(cipher, on_service=lambda self: self.send_body(body, length))


def right_packet_first(self):
    """one packet whose length is a whole block, to be ignored, then the answer: the length check must let it through"""
    self.send_body(bytes([4, IGNORE]) + b'z' * 14)
    Server.on_service(self)


def forged(forge):
    """the answer to the service request with another MAC"""
    def on_service(self):
        self.tx.forge = forge
        Server.on_service(self)
    return on_service


def forged_status(self, rid, count):
    """the answer to a request, signed with zeros"""
    time.sleep(0.2) # the client waits by then: its option "nomac" needs it
    self.tx.forge = lambda tag: bytes(len(tag))
    self.status(rid)


def cut_off(keep):
    """the first bytes of a right packet, then the connection ends"""
    def on_service(self):
        body = self.pack(bytes([SERVICE_ACCEPT]) + self.service_accept)
        self.conn.sendall(self.tx.seal(self.tx_seq, len(body), body)[:keep])
        raise Closed()
    return on_service


def dribble(self, body, length=None):
    """every byte of a short packet on its own, so the reader starts again at each place of it"""
    length = len(body) if length is None else length
    data = self.tx.seal(self.tx_seq, length, body) if self.tx else u32(length) + body
    step = 1 if self.tx and len(data) < 200 else len(data)
    for i in range(0, len(data), step):
        self.conn.sendall(data[i:i + step])
        time.sleep(0.002 if step == 1 else 0)
    self.tx_seq = (self.tx_seq + 1) & 0xFFFFFFFF


def refused_renewal(**offer):
    """a renewal of the keys with nothing in common"""
    def answer(self, rid, count):
        for name, value in offer.items():
            setattr(self, name, value)
        self.exchange()
    return {FXP_MKDIR: answer}


def disconnect(self, rid, count):
    self.send(bytes([DISCONNECT]) + u32(11) + st('bye') + st(''))


def refused_in_login(self, p):
    """the renewal comes when the client asks about its key or sends its password"""
    if b'publickey' not in p and b'tandem123' not in p:
        return Server.on_auth(self, p)
    self.macs = UMAC
    self.exchange()


def renewed_in_login(self, p):
    self.exchange()
    Server.on_auth(self, p)


def renewed_behind_question(self):
    """the server starts the renewal while the client waits for the answer of the user: the answer comes before the client's KEXINIT"""
    Server.on_kbdint(self)
    self.exchange()


def refused_while_sending(self, rid, count):
    """the refused renewal follows the answer at once: the client finds it while it sends the next request or waits for it"""
    self.fxp(FXP_HANDLE, rid + st('h1'))
    self.macs = UMAC
    self.c2s = self.s2c = CTR
    self.exchange()


def closed_in_renewal(self, rid, count):
    self.send(self.kexinit())
    self.recv()
    raise Closed()


def renewal_with_bad_signature(self, rid, count):
    self.make_signature = lambda r, s: mpint(r) + mpint(s ^ 1)
    self.exchange()


ETM_ROWS = [
    # the issue; with the list of 0.7.0 it is refused, whatever the cipher
    ('issue-ctr', 'readdir', both(CTR + '|' + ISSUE, agreed='cipher=%s/%s mac=%s/%s' % (CTR, CTR, E256, E256)), OK),
    ('issue-chacha', 'readdir', both(CHACHA + '|' + ISSUE, agreed='cipher=%s/%s' % (CHACHA, CHACHA)), OK),
    ('issue-ctr-list-of-0.7.0', 'handshake:macs=%s,%s' % (SHA256, SHA512), both(CTR + '|' + ISSUE, says=NO_MAC),
     'fail handshake -5'),
    ('issue-chacha-list-of-0.7.0', 'handshake:macs=%s,%s' % (SHA256, SHA512), both(CHACHA + '|' + ISSUE), OK),
    # a server that worked before agrees on the same as before
    ('order-all-macs', 'readdir', both(CTR + '|' + ALL_MACS, agreed='mac=%s/%s' % (SHA256, SHA256)), OK),
    ('order-sha512-and-etm', 'readdir', both(CTR + '|' + ','.join((E256, E512, SHA512)),
                                             agreed='mac=%s/%s' % (SHA512, SHA512)), OK),
    ('order-both-etm', 'readdir', both(CTR + '|' + ','.join((E512, E256)), agreed='mac=%s/%s' % (E256, E256)), OK),
    ('order-each-direction', 'readdir', dict(c2s=CTR + '|' + ALL_MACS, s2c=CE512,
                                             agreed='mac=%s/%s' % (SHA256, E512)), OK),
    # nothing in common: the message names the first kind, in words of its own
    ('none-kex', 'handshake', dict(kex=OTHER_KEX, says=NO_KEX), 'fail handshake -5'),
    ('none-host-key', 'handshake', dict(host_keys='ssh-rsa,ssh-dss', says=NO_HOST_KEY), 'fail handshake -5'),
    ('none-cipher', 'handshake', both('aes256-cbc,3des-cbc,arcfour', says=NO_CIPHER), 'fail handshake -5'),
    ('none-cipher-to-client', 'handshake', dict(s2c='aes256-cbc', says=NO_CIPHER), 'fail handshake -5'),
    ('none-mac', 'handshake', both(CTR + '|' + UMAC, says=NO_MAC), 'fail handshake -5'),
    ('none-mac-to-client', 'handshake', dict(c2s=CTR, s2c=CTR + '|' + UMAC, says=NO_MAC), 'fail handshake -5'),
    ('none-compression', 'handshake', dict(compression='zlib', says=NO_COMPRESSION), 'fail handshake -5'),
    ('none-kex-and-host-key', 'handshake', dict(kex=OTHER_KEX, host_keys='ssh-rsa', says=NO_KEX),
     'fail handshake -5'),
    ('none-of-all', 'handshake', dict(both('x|y'), kex='a', host_keys='b', compression='c', says=NO_KEX),
     'fail handshake -5'),
    ('none-kex-but-our-marker', 'handshake', dict(kex=OTHER_KEX + ',kex-strict-c-v00@openssh.com,ext-info-c',
                                                  says=NO_KEX), 'fail handshake -5'),
    ('none-text-of-the-server', 'handshake', both(CTR + '|%s%n%s\x1b[31mCall 555-hostile\r\n', says=NO_MAC),
     'fail handshake -5'),
    ('lists-cut', 'handshake', dict(kexinit=lambda self: Server.kexinit(self)[:70]), 'fail handshake -13'),
    ('lists-without-end', 'handshake', dict(kexinit=lambda self: Server.kexinit(self)[:-5]),
     'fail handshake -13'),
    # a renewal that fails ends the operation with its reason, not with the time-out
    ('renewal-no-mac', 'mkdir', both(CE256, answers=refused_renewal(c2s=CTR + '|' + UMAC, s2c=CTR + '|' + UMAC),
                                     says=NO_MAC), 'fail mkdir -5'),
    ('renewal-no-mac-chacha', 'mkdir', dict(answers={FXP_MKDIR: lambda self, rid, count: (
        setattr(self, 'macs', UMAC), self.exchange(), self.status(rid))}), OK),
    ('renewal-no-host-key', 'mkdir', both(CTR + '|' + SHA256, answers=refused_renewal(host_keys='ssh-rsa'),
                                          says=NO_HOST_KEY), 'fail mkdir -5'),
    ('renewal-no-kex', 'mkdir', both(CE256, answers=refused_renewal(kex=OTHER_KEX), says=NO_KEX),
     'fail mkdir -5'),
    ('renewal-no-mac-upload', 'upload', transfer((9,), CE256, CTR + '|' + UMAC, says=NO_MAC), 'fail upload'),
    ('renewal-no-mac-download', 'download', transfer((9,), CE512, CTR + '|' + UMAC, says=NO_MAC), 'fail download'),
    # the plug-in sees by this code that no key and no password was refused
    ('renewal-no-mac-in-login', 'key-ec', both(CTR, on_auth=refused_in_login, says=NO_MAC), 'fail login -5'),
    ('renewal-no-mac-in-password-login', 'login', both(CTR, on_auth=refused_in_login, says=NO_MAC), 'fail login -5'),
    # the same with something in common: the login goes on behind the renewal (the library alone ends the connection)
    ('renewal-in-login', 'key-ec', both(CTR, on_auth=renewed_in_login), OK),
    ('renewal-in-password-login', 'login', dict(on_auth=renewed_in_login), OK),
    ('renewal-in-questions', 'kbdint', dict(on_auth=renewed_in_login, kex=X25519), OK),
    ('renewal-while-user-thinks', 'kbdint', dict(on_kbdint=renewed_behind_question), OK),
    ('renewal-no-mac-readdir', 'readdir', both(CE256, answers={FXP_OPENDIR: refused_while_sending}, says=NO_MAC),
     'fail readdir -5'),
    ('renewal-closed', 'mkdir', dict(answers={FXP_MKDIR: closed_in_renewal}), 'fail mkdir -13'),
    ('disconnect-in-operation', 'mkdir', dict(answers={FXP_MKDIR: disconnect}), 'fail mkdir'),
    ('renewal-lists-cut', 'mkdir', dict(answers=refused_renewal(kexinit=lambda: bytes([KEXINIT]) + bytes(90))),
     'fail mkdir -5'),
    ('renewal-bad-signature', 'mkdir', both(CE256, answers={FXP_MKDIR: renewal_with_bad_signature}), 'fail mkdir'),
]
for bits in (128, 192, 256):
    for mac in (E256, E512, SHA512):
        cipher, short = 'aes%d-ctr|%s' % (bits, mac), 'aes%d-%s' % (bits, mac[5:].split('@')[0])
        ETM_ROWS += [('up-%s' % short, 'upload', transfer((), cipher), OK),
                     ('down-%s' % short, 'download', transfer((), cipher), OK),
                     ('up-rekey-%s' % short, 'upload', transfer((1, 9), cipher), OK),
                     ('down-rekey-%s' % short, 'download', transfer((1, 9), cipher), OK)]
CHANGES = {'etm256': CE256, 'etm512': CE512, 'mac256': CTR + '|' + SHA256, 'mac512': CTR + '|' + SHA512,
           'chacha': CHACHA + '|' + E256}
for a, before in CHANGES.items():
    for b, after in CHANGES.items():
        if a != b and 'etm' in a + b:
            ETM_ROWS += [('up-%s-to-%s' % (a, b), 'upload', transfer((2, 9), before, after), OK),
                         ('down-%s-to-%s' % (a, b), 'download', transfer((2, 9), before, after), OK),
                         ('slow-%s-to-%s' % (a, b), 'mkdir', slow_rekey(before, after, 40), OK),
                         ('mixed-%s-%s' % (a, b), 'readdir', dict(c2s=before, s2c=after), OK)]
for name, cipher, size in (('etm256', CE256, 32), ('etm512', CE512, 64)):
    ETM_ROWS += [('strict-%s' % name, 'readdir', both(cipher, **STRICT), OK),
                 ('strict-up-rekey-%s' % name, 'upload', dict(transfer((1, 9), cipher), **STRICT), OK),
                 ('strict-down-rekey-%s' % name, 'download', dict(transfer((1, 9), cipher), **STRICT), OK),
                 ('dribble-%s' % name, 'readdir', both(cipher, send_body=dribble), OK),
                 ('half-packet-%s' % name, 'mkdir', both(cipher, answers={FXP_MKDIR: rekey_with_half_packet}), OK),
                 ('bad-mac-%s' % name, 'login', both(cipher, on_service=forged(lambda tag: bytes([tag[0] ^ 1]) + tag[1:])),
                  'fail handshake'),
                 ('bad-mac-end-%s' % name, 'login', both(cipher, on_service=forged(lambda tag: tag[:-1] + bytes([tag[-1] ^ 1]))),
                  'fail handshake'),
                 ('empty-payload-%s' % name, 'login', etm_packet(cipher, 16, 16, 15), 'fail handshake')]
    ETM_ROWS += [('length-%s-%x' % (name, n), 'login', etm_packet(cipher, n, k), 'fail handshake') for n, k in
                 [(n, n) for n in (0, 1, 2, 12, 15, 17, 24, 31, 35)] +
                 [(n, 64) for n in (0x7fffffff, 0x80000000, BIG, 0xffffffff)]]
    ETM_ROWS += [('length-%s-%d' % (name, n), 'login', etm_packet(cipher, n, n), SOUND) for n in (34992, 35008, 39984, 40000)]
    ETM_ROWS += [('padding-%s-%d' % (name, n), 'login', etm_packet(cipher, 16, 16, n), 'fail handshake') for n in (16, 17, 255)]
    ETM_ROWS += [('cut-%s-%d' % (name, n), 'login', both(cipher, on_service=cut_off(n)), 'fail handshake')
                 for n in (1, 3, 4, 5, 15, 16, 20, 35, 36, 36 + size - 1)]
# no memory in the middle of a renewal: with half of the new keys the goodbye message must not be sent
ETM_ROWS += [('renewal-no-memory-%02d' % n, 'mkdir:refuse=%d' % n, both(CE512, answers={
    FXP_MKDIR: lambda self, rid, count: (self.exchange(), self.status(rid))}), SOUND) for n in range(8, 26)]
for mac in MACS:
    # no memory for the MAC of the answer, or of the request; a MAC of zeros is never right
    answer = both(CTR + '|' + mac, answers={FXP_MKDIR: forged_status})
    ETM_ROWS += [('no-memory-for-mac-%s' % mac.split('@')[0], 'mkdir:nomac', answer, 'fail mkdir'),
                 ('no-memory-for-own-mac-%s' % mac.split('@')[0], 'mkdir:nomac-send', both(CTR + '|' + mac, server_breaks='etm' in mac), 'fail mkdir'),
                 ('zeros-as-mac-%s' % mac.split('@')[0], 'mkdir', answer, 'fail mkdir')]


# ---- what OpenSSL brought (feature 572): AES-GCM, Curve25519, Ed25519, and no SHA-1 signature

ED = dict(host_keys='ssh-ed25519')


def changed(at):
    """one bit of the server's answer is wrong"""
    return lambda self, q: q[:at] + bytes([q[at] ^ 1]) + q[at + 1:]


def other_kex(self, rid, count):
    """two renewals with another method each, then the answer"""
    for kex in (X25519, MLKEM):
        self.kex = kex
        self.exchange()
    self.status(rid)


def bad_renewal(point):
    """a transfer whose second renewal brings a wrong answer of the post-quantum exchange"""
    options = transfer((2, 9), GCM256, kex=MLKEM, **ED)
    on_sftp = options['on_sftp']

    def step(self, kind, rid, r):
        if getattr(self, 'transfers', 0) == 8:
            self.point = point.__get__(self)
        on_sftp(self, kind, rid, r)
    return dict(options, on_sftp=step)


def sig_algs(names):
    return early(msg(bytes([EXT_INFO]), u32(1), st(ALGS), st(names)))


TWO = ['rsa-sha2-512', 'rsa-sha2-256']
NEW_ROWS = [
    # the server of today keeps the host key type version 0.8.0 stored
    ('hostkey-order-all', 'login', dict(host_keys='ssh-ed25519,rsa-sha2-512,ecdsa-sha2-nistp256',
                                        agreed='hostkey=ecdsa-sha2-nistp256'), OK),
    ('hostkey-rsa-512', 'stat', dict(host_keys='rsa-sha2-512', rsa_signs='rsa-sha2-512', agreed='hostkey=ssh-rsa'), OK),
    ('hostkey-rsa-256', 'stat', dict(host_keys='rsa-sha2-256', rsa_signs='rsa-sha2-256', agreed='hostkey=ssh-rsa'), OK),
    # a signature that is right in itself, but not made with the method both sides agreed on
    ('hostkey-rsa-512-signed-256', 'handshake', dict(host_keys='rsa-sha2-512', rsa_signs='rsa-sha2-256'), 'fail handshake'),
    ('hostkey-rsa-256-signed-512', 'handshake', dict(host_keys='rsa-sha2-256', rsa_signs='rsa-sha2-512'), 'fail handshake'),
    ('hostkey-rsa-for-ecdsa', 'handshake', dict(rsa_signs='rsa-sha2-512'), 'fail handshake'),
    ('hostkey-ed25519', 'stat', dict(ED, agreed='hostkey=ssh-ed25519'), OK),
    ('hostkey-ed25519-rekey', 'upload', dict(transfer((1, 9), GCM256), **ED), OK),
    ('hostkey-ed25519-wrong-signature', 'handshake', dict(ED, make_signature=lambda self, s, _: s[:-1] + bytes([s[-1] ^ 1])),
     'fail handshake'),
    ('renewal-with-another-host-key', 'mkdir', dict(ED, answers={FXP_MKDIR: rekey_other_host}), 'fail mkdir -13'),
    ('renewal-with-the-same-host-key', 'mkdir', dict(ED, answers={FXP_MKDIR: rekey_then_status}), OK),
    ('hostkey-ed25519-blob-cut', 'handshake', dict(ED, host_key_blob=st('ssh-ed25519')), 'fail handshake'),
    ('hostkey-ed25519-blob-false-length', 'handshake', dict(ED, host_key_blob=st('ssh-ed25519') + u32(BIG) + bytes(32)),
     'fail handshake'),
    ('hostkey-of-another-type', 'handshake', dict(ED, host_key_blob=st('ecdsa-sha2-nistp256') + st('nistp256') + st(
        b'\4' + bytes(64))), 'fail handshake'),
    ('kex-curve25519', 'stat', dict(kex=X25519, agreed='kex=%s ' % X25519), OK),
    ('kex-curve25519-old-name', 'stat', dict(kex=X25519_OLD, agreed='kex=%s ' % X25519_OLD), OK),
    ('kex-curve25519-first', 'stat', dict(kex=','.join((X25519, 'ecdh-sha2-nistp256', G14)), agreed='kex=%s ' % X25519), OK),
    ('kex-curve25519-zeros', 'handshake', dict(kex=X25519, point=bytes(32)), 'fail handshake'),
    ('kex-curve25519-order-1', 'handshake', dict(kex=X25519, point=b'\1' + bytes(31)), 'fail handshake'),
    ('kex-curve25519-order-8', 'handshake', dict(kex=X25519, point=bytes.fromhex(
        'e0eb7a7c3b41b8ae1656e3faf19fc46ada098deb9c32b1fd866205165f49b800')), 'fail handshake'),
    # RFC 5656, 4: a point may come without its y; infinity, a single zero, is none
    ('kex-ecdh-compressed', 'handshake', dict(kex='ecdh-sha2-nistp256', point=lambda self, q: bytes([2 + (q[-1] & 1)]) + q[1:33]),
     OK),
    ('kex-ecdh-infinity', 'handshake', dict(kex='ecdh-sha2-nistp256', point=lambda self, q: b'\0'), 'fail handshake'),
    ('kex-curve25519-rekey', 'upload', dict(transfer((1, 9), GCM256), kex=X25519), OK),
    # an RSA key: only SHA-2, whatever the server says; `trouble` says so in every other row too
    ('sign-announced-both', 'key', dict(sig_algs('ssh-rsa,rsa-sha2-256,rsa-sha2-512'), sign_algorithms=TWO[:1]), OK),
    ('sign-announced-256', 'key', dict(sig_algs('ssh-rsa,rsa-sha2-256'), sign_algorithms=TWO[1:]), OK),
    ('sign-announced-sha1-only', 'key', dict(sig_algs('ssh-rsa,ssh-dss'), sign_algorithms=[], sha1='no'),
     'fail login -51'),
    ('sign-announced-nothing-in-list', 'key', dict(sig_algs(''), sign_algorithms=[]), 'fail login'),
    ('sign-announced-ed25519-only', 'key', dict(sig_algs('ssh-ed25519'), sign_algorithms=[], sha1='maybe'),
     'fail login -51'),
    ('sign-not-announced', 'key', dict(sign_algorithms=TWO[:1]), OK),
    ('sign-not-announced-256', 'key', dict(accepts=TWO[1:], sign_algorithms=TWO), OK),
    ('sign-not-announced-sha1-only', 'key', dict(accepts=['ssh-rsa'], sign_algorithms=TWO, sha1='maybe'), 'fail login -18'),
    ('sign-announced-refused', 'key', dict(sig_algs('rsa-sha2-256,rsa-sha2-512'), accepts=[], sign_algorithms=TWO[:1], sha1='no'),
     'fail login -18'),
    # the server accepts the key and wants a second step: that is not a refused algorithm
    ('sign-first-step', 'key', dict(sign_algorithms=TWO[:1], on_login=msg(
        bytes([UA_FAILURE]), st('password'), b'\1')), 'fail login -19'),
    ('sign-ecdsa-refused-once', 'key-ec', dict(accepts=[], sign_algorithms=['ecdsa-sha2-nistp256']), 'fail login -18'),
    ('sign-ed25519', 'key-ed', dict(sign_algorithms=['ssh-ed25519']), OK),
    ('sign-ed25519-old-list', 'key-ed', dict(sig_algs('rsa-sha2-256'), sign_algorithms=['ssh-ed25519']), OK),
    ('sign-ed25519-refused', 'key-ed', dict(accepts=[], sign_algorithms=['ssh-ed25519']), 'fail login -18'),
]
for name, size in (('31', 31), ('33', 33), ('0', 0), ('1000', 1000)):
    NEW_ROWS += [('kex-curve25519-size-' + name, 'handshake', dict(kex=X25519, point=b'\x09' * size), 'fail handshake'),
                 ('hostkey-ed25519-key-size-' + name, 'handshake', dict(ED, host_key_blob=st('ssh-ed25519') + st(b'k' * size)),
                  'fail handshake'),
                 ('hostkey-ed25519-signature-size-' + name, 'handshake', dict(
                     ED, make_signature=lambda self, s, _, size=size: (s * 20)[:size]), 'fail handshake')]
# the post-quantum exchange (feature 573): the answer is 1088 bytes of ML-KEM-768 and 32 of X25519
NEW_ROWS += [
    ('kex-mlkem', 'stat', dict(kex=MLKEM, agreed='kex=%s ' % MLKEM), OK),
    ('kex-mlkem-first', 'stat', dict(kex=','.join((G14, 'ecdh-sha2-nistp256', X25519, MLKEM)), agreed='kex=%s ' % MLKEM), OK),
    ('kex-mlkem-strict', 'readdir', dict(STRICT, kex=MLKEM, **ED), OK),
    ('kex-mlkem-up-rekey', 'upload', dict(transfer((1, 9), GCM256), kex=MLKEM), OK),
    ('kex-mlkem-down-rekey', 'download', dict(transfer((1, 9), CHACHA), kex=MLKEM, **ED), OK),
    ('kex-mlkem-dribble', 'readdir', both(GCM256, send_body=dribble, kex=MLKEM), OK),
    ('kex-mlkem-half-packet', 'mkdir', both(CTR, answers={FXP_MKDIR: rekey_with_half_packet}, kex=MLKEM), OK),
    ('kex-mlkem-to-other-and-back', 'mkdir', dict(kex=MLKEM, answers={FXP_MKDIR: other_kex}), OK),
    ('kex-mlkem-in-login', 'login', dict(kex=MLKEM, on_auth=renewed_in_login), OK),
    # ML-KEM has no "wrong" answer: a damaged one gives another secret, and the signature tells
    ('kex-mlkem-damaged-first', 'handshake', dict(kex=MLKEM, point=changed(0)), 'fail handshake -13'),
    ('kex-mlkem-damaged-last', 'handshake', dict(kex=MLKEM, point=changed(1087)), 'fail handshake -13'),
    ('kex-mlkem-damaged-x25519', 'handshake', dict(kex=MLKEM, point=changed(1088)), 'fail handshake -13'),
    ('kex-mlkem-x25519-zeros', 'handshake', dict(kex=MLKEM, point=lambda self, q: q[:1088] + bytes(32)), 'fail handshake -13'),
    ('kex-mlkem-zeros', 'handshake', dict(kex=MLKEM, point=lambda self, q: bytes(1120)), 'fail handshake -13'),
    ('kex-mlkem-reply-only-type', 'handshake', dict(kex=MLKEM, kex_reply=lambda self, reply: reply[:1]), 'fail handshake -13'),
    ('kex-mlkem-reply-cut', 'handshake', dict(kex=MLKEM, kex_reply=lambda self, reply: reply[:900]), 'fail handshake -13'),
    ('kex-mlkem-false-length', 'handshake', dict(kex=MLKEM, kex_reply=lambda self, reply: reply[:1] + st(b'k') + u32(BIG) + bytes(40)),
     'fail handshake -13'),
    ('kex-mlkem-bad-signature', 'handshake', dict(ED, kex=MLKEM, make_signature=lambda self, s, _: s[:-1] + bytes([s[-1] ^ 1])),
     'fail handshake -13'),
    ('renewal-mlkem-damaged-up', 'upload', bad_renewal(changed(500)), 'fail upload -13'),
    ('renewal-mlkem-damaged-down', 'download', bad_renewal(changed(500)), 'fail download -13'),
    ('renewal-mlkem-short-up', 'upload', bad_renewal(lambda self, q: q[:1087]), 'fail upload -13'),
    ('renewal-mlkem-empty-down', 'download', bad_renewal(lambda self, q: b''), 'fail download -13'),
]
NEW_ROWS += [('kex-mlkem-size-%d' % size, 'handshake', dict(kex=MLKEM, point=lambda self, q, size=size: (q * 9)[:size]), 'fail handshake -13')
             for size in (0, 1, 31, 32, 1087, 1088, 1089, 1119, 1121, 1152, 2240, 9000)]

# the user stops (feature 573): the server has 0.7 s for its answer then, and the connection goes on when it comes
STOP_ROWS = [
    ('stop-answer-comes', 'mkdir-twice:stop=300', sftp(FXP_MKDIR, lambda self, rid, n: (time.sleep(0.6 if n == 1 else 0), self.status(rid))), OK),
    ('stop-silent', 'mkdir:stop=300', sftp(FXP_MKDIR, slow_answer(5)), 'stopped mkdir 950 1500'),
    ('stop-silent-but-busy', 'mkdir:stop=300', sftp(FXP_MKDIR, busy_answer(5, ignored, None, 0.05)), 'stopped mkdir 950 1500'),
    ('stop-silent-but-stderr', 'mkdir:stop=300', sftp(FXP_MKDIR, busy_answer(5, stderr_text, None, 0.05)), 'stopped mkdir 950 1500'),
    ('stop-read-trickle', 'read:stop=800', sftp(FXP_READ, trickle), 'stopped read 1300 2100'),
    ('stop-upload-not-read', 'upload:stop=900', dict(slow_reader=True, on_sftp=stops_reading(ignored)), 'stopped upload 1000 2000'),
    # a slow line: the answers to what is on its way come one after another, and the connection stays
    *[('stop-slow-%s-keeps-%d' % (way, ms), '%s:stop=%d,keeps' % (way, ms), transfer((), CHACHA, pause=0.3, every=1), OK)
      for way in ('upload', 'download') for ms in (400, 550, 700, 1000)],
    # ... but not for ever: twenty answers would take six seconds
    ('stop-upload-many-answers', 'upload:stop=700,keeps', dict(transfer((), CHACHA, pause=0.3, every=1, first=20), slow_reader=False),
     'stopped upload/close 500 2250'),
    # each request is answered within its time, but all of them together have one limit
    ('stop-many-requests', 'mkdir-many:stop=300', sftp(FXP_MKDIR, lambda self, rid, n: (time.sleep(0.6), self.status(rid))),
     'stopped mkdir-many 2100 2600'),
    ('stop-in-renewal', 'mkdir:stop=300', dict(answers={FXP_MKDIR: lambda self, rid, n: (self.send(self.kexinit()), time.sleep(5))}),
     'stopped mkdir 950 1500'),
    ('stop-login', 'login:stop-login=300', dict(on_login=lambda self: time.sleep(5)), 'stopped login 250 700'),
    ('stop-handshake', 'handshake:stop-login=300', dict(kexinit=lambda self: time.sleep(5) or b''), 'stopped handshake 250 700'),
    ('stop-handshake-no-banner', 'handshake:stop-login=300', dict(run=lambda self: time.sleep(5)), 'stopped handshake 250 700'),
]
NEW_ROWS += STOP_ROWS
# messages that bring nothing, one after another: they must not put the time-out off for ever
NEW_ROWS += [('busy-%s-%s' % (name, step), step, sftp(FXP_MKDIR if step == 'mkdir' else FXP_LSTAT, busy_answer(9, f, None, 0.05)), 'timeout %s 3900 7000' % step)
             for name, f in (('empty-data', empty_data), ('channel-success', channel_success), ('ignore', ignored), ('global-request', global_request)) for step in ('mkdir', 'stat')]
GCM_CHANGES = {'gcm256': GCM256, 'gcm128': GCM128, 'chacha': CHACHA, 'ctr': CTR + '|' + SHA256, 'etm512': CE512}
for a, before in GCM_CHANGES.items():
    for b, after in GCM_CHANGES.items():
        if a != b and 'gcm' in a + b:
            NEW_ROWS += [('up-%s-to-%s' % (a, b), 'upload', transfer((2, 9), before, after), OK),
                         ('down-%s-to-%s' % (a, b), 'download', transfer((2, 9), before, after), OK),
                         ('slow-%s-to-%s' % (a, b), 'mkdir', slow_rekey(before, after, 40), OK),
                         ('mixed-%s-%s' % (a, b), 'readdir', dict(c2s=before, s2c=after), OK)]
for name, cipher in (('gcm256', GCM256), ('gcm128', GCM128)):
    NEW_ROWS += [('agree-%s' % name, 'readdir', both(cipher, agreed='cipher=%s/%s' % (cipher, cipher)), OK),
                 ('up-%s' % name, 'upload', transfer((), cipher), OK),
                 ('down-%s' % name, 'download', transfer((), cipher), OK),
                 ('up-rekey-%s' % name, 'upload', transfer((1, 9), cipher), OK),
                 ('down-rekey-%s' % name, 'download', transfer((1, 9), cipher), OK),
                 ('strict-%s' % name, 'readdir', both(cipher, **STRICT), OK),
                 ('strict-down-rekey-%s' % name, 'download', dict(transfer((1, 9), cipher), **STRICT), OK),
                 ('dribble-%s' % name, 'readdir', both(cipher, send_body=dribble), OK),
                 ('half-packet-%s' % name, 'mkdir', both(cipher, answers={FXP_MKDIR: rekey_with_half_packet}), OK),
                 ('bad-tag-%s' % name, 'login', both(cipher, on_service=forged(lambda tag: bytes([tag[0] ^ 1]) + tag[1:])),
                  'fail handshake'),
                 ('bad-tag-end-%s' % name, 'login', both(cipher, on_service=forged(lambda tag: tag[:-1] + bytes([tag[-1] ^ 1]))),
                  'fail handshake'),
                 ('zero-tag-%s' % name, 'mkdir', both(cipher, answers={FXP_MKDIR: forged_status}), 'fail mkdir'),
                 ('empty-payload-%s' % name, 'login', etm_packet(cipher, 16, 16, 15), 'fail handshake')]
    NEW_ROWS += [('length-%s-%x' % (name, n), 'login', etm_packet(cipher, n, k), 'fail handshake') for n, k in
                 [(n, n) for n in (*range(16), 17, 24, 31, 35)] +
                 [(n, 64) for n in (1, 11, 12, 0x7fffffff, 0x80000000, BIG, 0xffffffff)]]
    NEW_ROWS += [('length-%s-10-is-right' % name, 'login', both(cipher, on_service=right_packet_first), OK)]
    NEW_ROWS += [('length-%s-%d' % (name, n), 'login', etm_packet(cipher, n, n), SOUND) for n in (34992, 35008, 39984, 40000)]
    NEW_ROWS += [('padding-%s-%d' % (name, n), 'login', etm_packet(cipher, 16, 16, n), 'fail handshake') for n in (16, 17, 255)]
    NEW_ROWS += [('cut-%s-%d' % (name, n), 'login', both(cipher, on_service=cut_off(n)), 'fail handshake')
                 for n in (1, 3, 4, 5, 15, 16, 19, 20, 35, 36, 51)]
NEW_ROWS += [('renewal-no-memory-new-%02d' % n, 'mkdir:refuse=%d' % n, both(GCM256, kex=X25519, **ED, answers={
    FXP_MKDIR: lambda self, rid, count: (self.exchange(), self.status(rid))}), SOUND) for n in range(5, 24)]


MAX_CPU = 1000  # ms for one step: a wait must not be a busy loop


# No memory, for the library or for OpenSSL, at every single place from the first message to the end of a whole visit: nothing crashes or
# leaks, and nobody waits for an answer that was lost. The numbers are far behind the last block such a visit asks for.
MEMORY_ROWS = [('%s-%d' % (name, n), '%s:%s=%d' % (operation, name, n), dict(both(cipher), kex=kex, host_keys=host_key), 'ok or fail')
               for name, count in (('no-memory', 450), ('no-openssl-memory', 3900))
               for operation, cipher, kex, host_key, part in (('readdir', GCM256, MLKEM, 'ssh-ed25519', 0),
                                                              ('read', CE256, 'ecdh-sha2-nistp256', 'ecdsa-sha2-nistp256', 1),
                                                              ('stat', CTR, X25519, 'rsa-sha2-512', 2))
               for n in range(1 + part, count, 3)]
# feature 575: the classic exchanges, and the reading of every kind of key file ('key-costly': no memory must not open the
# way to a cost nobody checked)
MEMORY_ROWS += [('%s-%s-%d' % (kex, name, n), 'handshake:%s=%d' % (name, n), dict(both(GCM256), kex=kex), 'ok or fail')
                for name, count in (('no-memory', 150), ('no-openssl-memory', 900)) for kex, part in ((G14, 0), (GEX, 1))
                for n in range(1 + part, count, 2)]
MEMORY_ROWS += [('%s-%s-%d' % (kind, name, n), '%s:%s=%d' % (kind, name, n), {}, 'ok or fail')
                for kind, count, step in (('key-costly', 50, 1), ('key-halves-right', 180, 1), ('key-ed-enc', 180, 1), ('key-ec-enc', 420, 2),
                                          ('key-rsa-enc', 420, 2), ('key-ed-p8-enc', 4400, 11), ('key-ec-p8-enc', 4400, 11),
                                          ('key-rsa-p8-enc', 4400, 11), ('key-rsa-pem-enc', 4400, 11))
                for name, most, by in (('key-memory', 56, 1), ('key-openssl-memory', count, step)) for n in range(1, most, by)]


def free_port():
    """Windows keeps the port of a closed connection for two minutes: thousands of quick rows use all of them up"""
    for _ in range(40):
        try:
            listener = socket.create_server(('127.0.0.1', 0))
            socket.create_server(('127.0.0.1', 0)).close() # the client needs one too
            return listener
        except OSError:
            time.sleep(5)
    raise OSError('no free port for 200 s')


def run_row(exe, key_files, row):
    name, operation, options, expected = row
    options = dict(options)
    agreed, says, sha1 = options.pop('agreed', ''), options.pop('says', None), options.pop('sha1', None)
    breaks = options.pop('server_breaks', False)
    prints, secret = options.pop('prints', None), options.pop('secret', None)
    receive_buffer = options.pop('receive_buffer', 0)
    options['client'] = process = {'pid': 0}
    listener = free_port()
    listener.settimeout(20)
    if options.get('slow_reader'):
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
    if receive_buffer:
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, receive_buffer)
    trouble = []

    def serve():
        try:
            conn, _ = listener.accept()
        except OSError as e:
            trouble.append('no connection: %s' % e)
            return
        with conn:
            conn.settimeout(20)
            conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            try:
                server = Server(conn, options)
                try:
                    server.run()
                finally:
                    trouble.extend(server.trouble[:3])
                    if server.sign_algorithms is not None and server.asked != server.sign_algorithms:
                        trouble.append('SHA-1 rule: the client asked about %s' % server.asked)
            except (Closed, OSError):
                pass
            except Exception as e:  # a mistake of this script must not pass for a refusal
                trouble.append('server: %s: %s' % (type(e).__name__, e))
    thread = threading.Thread(target=serve, daemon=True)
    thread.start()
    command = [exe, str(listener.getsockname()[1]), operation]
    if operation.startswith('key'):
        key_file, _, more = operation.partition(':')
        command[2] = 'key:' + more
        command += [key_files[key_file], 'a passphrase']
    env = dict(os.environ, TC575_SECRETS=key_files['secrets'][secret]) if secret else None
    try:
        with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, errors='replace', env=env) as client:
            process['pid'] = client.pid
            try:
                code, out = 0, ''.join(client.communicate(timeout=40))
                code = client.returncode
            except subprocess.TimeoutExpired:
                client.kill()
                raise
    except subprocess.TimeoutExpired:
        code, out = -1, ''
    thread.join(5)
    listener.close()
    # OpenSSL 3.5 keeps the lock of its store of decoders when the entry cannot be put into it (decoder_pkey.c, behind
    # lh_DECODER_CACHE_ENTRY_insert), and the next use waits for ever. Not ours, and only without memory for these 24 bytes
    if code == 4 and expected == 'ok or fail' and re.search(r'^REFUSED \S*crypto.lhash.lhash\.c:', out, re.M) and '-p8-' in name:
        code = 0

    failed = re.search(r'^STAGE (\S+) fail (-?\d+) (\d+) (.*)$', out, re.M)
    problems = ['exit %d' % code] if code != 0 else []
    for step, ms in re.findall(r'^CPU (\S+) (\d+)', out, re.M):
        if int(ms) > MAX_CPU and not name.startswith('endless-'):
            problems.append('%s took %s ms of processor time' % (step, ms))
    if agreed and not re.search('^AGREED .*' + re.escape(agreed), out, re.M):
        problems.append('agreed on something else: %s' % ''.join(re.findall('^AGREED (.*)', out, re.M)))
    if says and (not failed or not failed[4].startswith(says + ' (last ')):
        problems.append('another message')
    if prints and prints + '\n' not in out:
        problems.append('does not print "%s"' % prints)
    if sha1 and 'SHA1 %s\n' % sha1 not in out:
        problems.append('not SHA1 %s' % sha1)
    if 'refuse=' in operation and 'REFUSED' not in out:
        problems.append('no memory was refused')
    if 'nomac' in operation and 'NOMAC 1' not in out:
        problems.append('no MAC computation was refused')
    if expected == 'ok' and failed:
        problems.append('%s failed' % failed[1])
    elif expected == 'ok or fail' and failed and failed[2] == '-9':
        problems.append('%s ended only by the time-out' % failed[1])
    elif expected.startswith(('timeout ', 'stopped ')):
        step, least, most = (expected.split() + [3900, 5500])[1:4]
        if not failed or failed[1] not in step.split('/') or failed[2] != ('-9' if expected.startswith('timeout') else '-44'):
            problems.append('%s was expected to end with the time-out or the stop' % step)
        elif not int(least) <= int(failed[3]) <= int(most):
            problems.append('%s ended after %s ms' % (step, failed[3]))
    elif expected.startswith(('fail ', 'late ')):
        step, code = (expected.split() + [None])[1:3]
        if not failed or failed[1] != step:
            problems.append('%s was expected to be refused' % step)
        elif expected.startswith('fail') and int(failed[3]) > 3000:
            problems.append('%s ended only by the time-out' % step)
        elif code and failed[2] != code:
            problems.append('%s ended with %s, not %s' % (step, failed[2], code))
    elif expected.startswith('ENTRIES '):
        if failed or expected + '\n' not in out:
            problems.append('another number of entries: %s' % ''.join(re.findall(r'^ENTRIES (\d+)', out, re.M)))
    elif expected not in ('ok', 'sound', 'ok or fail'):
        problems.append('the row expects something nobody checks')
    detail = ' | '.join(line for line in out.splitlines() if line.startswith(('[', 'STACK')) or ' fail ' in line)
    problems += trouble if expected == 'ok' else [t for t in trouble if t.startswith(('SHA-1', 'server: ')[:1 if breaks else 2])]
    return not problems, name, expected, problems, detail + ''.join(' | ' + t for t in trouble)


def main():
    args = sys.argv[1:]
    macs = None
    if '--macs' in args:
        at = args.index('--macs')
        macs = Server.macs = args[at + 1]
        del args[at:at + 2]
    if not 1 <= len(args) <= 2: # an unknown one is not passed over: a run that was to have other MACs looked right (572)
        print(__doc__)
        return 2
    part = args[1] if len(args) > 1 else ''
    rows = MEMORY_ROWS if part == 'memory' else [r for r in ROWS + ROWS_575 + ROWS_576 + ROWS_577 + ([] if macs else ETM_ROWS + NEW_ROWS) if part in r[0]]
    passed = 0
    with tempfile.TemporaryDirectory(prefix='tc_hostile_') as folder:
        key_files = {'secrets': {}}
        for name, key in (('key', rsa.generate_private_key(65537, 2048)),
                          ('key-ec', ec.generate_private_key(ec.SECP256R1())),
                          ('key-ed', ed25519.Ed25519PrivateKey.generate())):
            key_files[name] = os.path.join(folder, name)
            with open(key_files[name], 'wb') as f:
                f.write(key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.OpenSSH,
                                          serialization.NoEncryption()))
        locked = serialization.BestAvailableEncryption(b'a passphrase')
        openssh, pkcs8, classic = (serialization.PrivateFormat.OpenSSH, serialization.PrivateFormat.PKCS8,
                                   serialization.PrivateFormat.TraditionalOpenSSL)
        for name, key, form in (('key-rsa-enc', rsa.generate_private_key(65537, 2048), openssh),
                                ('key-rsa-p8-enc', rsa.generate_private_key(65537, 2048), pkcs8),
                                ('key-rsa-pem-enc', rsa.generate_private_key(65537, 2048), classic),
                                ('key-ec-enc', ec.generate_private_key(ec.SECP256R1()), openssh),
                                ('key-ec-p8-enc', ec.generate_private_key(ec.SECP256R1()), pkcs8),
                                ('key-ed-enc', ed25519.Ed25519PrivateKey.generate(), openssh),
                                ('key-ed-p8-enc', ed25519.Ed25519PrivateKey.generate(), pkcs8)):
            key_files[name] = os.path.join(folder, name)
            with open(key_files[name], 'wb') as f:
                f.write(key.private_bytes(serialization.Encoding.PEM, form, locked))
            if 'ed' not in name: # the private numbers, as they lie in the memory of this processor and as they are sent
                n = key.private_numbers()
                n = n.private_value if 'ec' in name else n.d
                size = (n.bit_length() + 7) // 8
                key_files['secrets'][name] = '%s,%s' % (n.to_bytes(size, 'little').hex(), n.to_bytes(size, 'big').hex())
        for name, data in KEY_FILES.items():
            key_files[name] = os.path.join(folder, name)
            with open(key_files[name], 'wb') as f:
                f.write(data)
        with concurrent.futures.ThreadPoolExecutor(8) as pool:
            for ok, name, expected, problems, detail in pool.map(
                    lambda row: run_row(args[0], key_files, row), rows):
                passed += ok
                print('%-4s %-34s [%s] %s%s' % ('PASS' if ok else 'FAIL', name, expected, ', '.join(problems),
                                                '\n       ' + detail if detail else ''))
    print('TOTAL: %d of %d rows passed%s' % (passed, len(rows), ', MACs of the server: ' + macs if macs else ''))
    return 2 if not rows else 0 if passed == len(rows) else 1


if __name__ == '__main__':
    sys.exit(main())
