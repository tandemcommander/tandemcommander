# SPDX-License-Identifier: GPL-2.0-or-later
"""Feature 572: what the plug-in's SSH library can talk to, against a local paramiko server.

    python matrix572.py CLIENT_EXE [row name part]

CLIENT_EXE = hostile_packets.exe (HOSTILE_EXE_OUT=<file> src/plugins/sftp/test/run_hostile_packets.cmd);
it offers the algorithms of src/plugins/sftp/sshalgs.h and reads the key and logs in with the plug-in's own code
(since 573 sshkey.cpp and sshlink.cpp over libssh).
Every key is made by this run in a temporary folder that is removed at the end.
Exit: 0 = every row passed.
"""
import base64
import os
import socket
import subprocess
import sys
import tempfile
import threading

import paramiko
from cryptography.hazmat.primitives import serialization as ser
from cryptography.hazmat.primitives.asymmetric import ec, ed25519, rsa

PEM, OPENSSH, PKCS8 = ser.PrivateFormat.TraditionalOpenSSL, ser.PrivateFormat.OpenSSH, ser.PrivateFormat.PKCS8
PASS = b'tandem123'
RSA, ECD, EDD = rsa.generate_private_key(65537, 2048), ec.generate_private_key(ec.SECP256R1()), \
    ed25519.Ed25519PrivateKey.generate()
EC384, EC521 = ec.generate_private_key(ec.SECP384R1()), ec.generate_private_key(ec.SECP521R1())


def pem(key, form, password=None):
    return key.private_bytes(ser.Encoding.PEM, form,
                             ser.BestAvailableEncryption(password) if password else ser.NoEncryption())


def host(cls, key):
    import io
    return cls.from_private_key(io.StringIO(pem(key, OPENSSH).decode()))


HOSTS = {'rsa': host(paramiko.RSAKey, rsa.generate_private_key(65537, 2048)),
         'ecdsa': host(paramiko.ECDSAKey, ec.generate_private_key(ec.SECP256R1())),
         'ed25519': host(paramiko.Ed25519Key, ed25519.Ed25519PrivateKey.generate())}


def keygen(cipher, rounds=None):
    """an OpenSSH key file encrypted with this cipher, made by ssh-keygen"""
    with tempfile.TemporaryDirectory(prefix='matrix572_') as folder:
        path = os.path.join(folder, 'key')
        subprocess.run(['ssh-keygen', '-q', '-t', 'ed25519', '-N', PASS.decode(), '-C', 'test', '-Z', cipher, '-f', path],
                       check=True, stdin=subprocess.DEVNULL)
        with open(path, 'rb') as f:
            text = f.read()
    if rounds is None:
        return text
    lines = text.split(b'\n')
    data = base64.b64decode(b''.join(lines[1:-2]))
    at = data.index(b'bcrypt') + 6 + 4 + 4 + 16     # behind the lengths of the options and of the salt, and the salt
    data = data[:at] + rounds.to_bytes(4, 'big') + data[at + 4:]
    return lines[0] + b'\n' + base64.encodebytes(data) + lines[-2] + b'\n'


def der(tag, *parts):
    body = b''.join(parts)
    n = len(body)
    return bytes([tag]) + (bytes([n]) if n < 128 else b'\x82' + n.to_bytes(2, 'big')) + body


def number(n):
    return der(2, n.to_bytes(n.bit_length() // 8 + 1, 'big'))


def pkcs8(oid, *params):
    """an encrypted PKCS#8 file with this way of making the key; what is encrypted is nonsense"""
    body = der(0x30, der(0x30, der(6, bytes.fromhex(oid)), der(0x30, *params)), der(4, bytes(64)))
    return (b'-----BEGIN ENCRYPTED PRIVATE KEY-----\n' + base64.encodebytes(body) + b'-----END ENCRYPTED PRIVATE KEY-----\n')


PBES2, PBKDF2, SCRYPT = '2a864886f70d01050d', '2a864886f70d01050c', '2b06010401da47040b'
MD5_DES = '2a864886f70d010503'
SHA1_3DES, SHA1_RC2 = '2a864886f70d010c0103', '2a864886f70d010c0106'
AES256 = der(0x30, der(6, bytes.fromhex('60864801650304012a')), der(4, bytes(16)))


def pbes2(oid, *params):
    return pkcs8(PBES2, der(0x30, der(6, bytes.fromhex(oid)), der(0x30, der(4, b'saltsalt'), *params)), AES256)


class Srv(paramiko.ServerInterface):
    def get_allowed_auths(self, username):
        return 'publickey,password'

    def check_auth_password(self, username, password):
        return paramiko.AUTH_SUCCESSFUL

    def check_auth_publickey(self, username, key):
        return paramiko.AUTH_SUCCESSFUL

    def check_channel_request(self, kind, chanid):
        return paramiko.OPEN_SUCCEEDED


def serve(listener, hosts, opts):
    conn, _ = listener.accept()
    t = paramiko.Transport(conn, server_sig_algs=opts.get('sigalgs', True))
    for h in hosts:
        t.add_server_key(HOSTS[h])
    so = t.get_security_options()
    for name in ('kex', 'ciphers', 'digests'):
        if name in opts:
            setattr(so, name, opts[name])
    t.set_subsystem_handler('sftp', paramiko.SFTPServer)
    try:
        t.start_server(server=Srv())
        t.join(15)
    except Exception:
        pass
    finally:
        t.close()


ALL = ['rsa', 'ecdsa', 'ed25519']
E = ['ecdsa']
# name, host keys, server options, operation, key file content, passphrase, expected text
ROWS = [
    ('host-ed25519-only', ['ed25519'], {}, 'login', None, None, 'hostkey=ssh-ed25519'),
    ('host-all-three-as-0.8.0', ALL, {}, 'login', None, None, 'hostkey=ecdsa-sha2-nistp256'),
    ('host-rsa-and-ed25519-as-0.8.0', ['rsa', 'ed25519'], {}, 'login', None, None, 'hostkey=ssh-rsa'), # the type of the key (573: of the algorithm before)
    ('kex-curve25519', E, {'kex': ('curve25519-sha256@libssh.org',)}, 'login', None, None, 'kex=curve25519-sha256@libssh.org'),
    ('cipher-aes256-gcm', E, {'ciphers': ('aes256-gcm@openssh.com',)}, 'login', None, None,
     'cipher=aes256-gcm@openssh.com/aes256-gcm@openssh.com'),
    ('cipher-aes128-gcm', E, {'ciphers': ('aes128-gcm@openssh.com',)}, 'login', None, None,
     'cipher=aes128-gcm@openssh.com/aes128-gcm@openssh.com'),
    ('key-ed25519-openssh', E, {}, 'key', pem(EDD, OPENSSH), None, 'STAGE login ok'),
    ('key-ed25519-openssh-pass', E, {}, 'key', pem(EDD, OPENSSH, PASS), PASS, 'STAGE login ok'),
    ('key-ed25519-pkcs8', E, {}, 'key', pem(EDD, PKCS8), None, 'STAGE login ok'),
    ('key-ed25519-pkcs8-pass', E, {}, 'key', pem(EDD, PKCS8, PASS), PASS, 'STAGE login ok'),
    ('key-rsa-pkcs8', E, {}, 'key', pem(RSA, PKCS8), None, 'STAGE login ok'),
    ('key-rsa-pkcs8-pass', E, {}, 'key', pem(RSA, PKCS8, PASS), PASS, 'STAGE login ok'),
    ('key-ecdsa-pkcs8', E, {}, 'key', pem(ECD, PKCS8), None, 'STAGE login ok'),
    ('key-ecdsa-pkcs8-pass', E, {}, 'key', pem(ECD, PKCS8, PASS), PASS, 'STAGE login ok'),
    ('key-ecdsa-pem', E, {}, 'key', pem(ECD, PEM), None, 'STAGE login ok'),
    ('key-ecdsa-pem-pass', E, {}, 'key', pem(ECD, PEM, PASS), PASS, 'STAGE login ok'),
    ('key-ecdsa384-pem', E, {}, 'key', pem(EC384, PEM), None, 'STAGE login ok'),
    ('key-ecdsa521-pkcs8', E, {}, 'key', pem(EC521, PKCS8), None, 'STAGE login ok'),
    ('key-rsa-pem', E, {}, 'key', pem(RSA, PEM), None, 'STAGE login ok'),
    ('key-rsa-pem-pass', E, {}, 'key', pem(RSA, PEM, PASS), PASS, 'STAGE login ok'),
    ('key-rsa-openssh', E, {}, 'key', pem(RSA, OPENSSH), None, 'STAGE login ok'),
    ('key-rsa-openssh-pass', E, {}, 'key', pem(RSA, OPENSSH, PASS), PASS, 'STAGE login ok'),
    ('key-ecdsa-openssh', E, {}, 'key', pem(ECD, OPENSSH), None, 'STAGE login ok'),
    ('key-ecdsa-openssh-pass', E, {}, 'key', pem(ECD, OPENSSH, PASS), PASS, 'STAGE login ok'),
    ('key-ecdsa384-openssh', E, {}, 'key', pem(EC384, OPENSSH), None, 'STAGE login ok'),
    ('key-rsa-no-sig-algs', E, {'sigalgs': False}, 'key', pem(RSA, PEM), None, 'STAGE login ok'),
    ('key-openssh-aes256-gcm', E, {}, 'key', keygen('aes256-gcm@openssh.com'), PASS, 'STAGE login ok'),
    ('wrong-pass-openssh-gcm', E, {}, 'key', keygen('aes256-gcm@openssh.com'), b'no', 'STAGE login fail -48'),
    # not ours: refused as a file, without a read behind its end
    ('key-openssh-chacha20', E, {}, 'key', keygen('chacha20-poly1305@openssh.com'), PASS, 'STAGE login fail -16'),
    # a file must not hold the login for hours; the same form with a normal number is only a wrong passphrase
    ('pbkdf2-normal', E, {}, 'key', pbes2(PBKDF2, number(1000)), PASS, 'STAGE login fail -48'),
    ('pbkdf2-endless', E, {}, 'key', pbes2(PBKDF2, number(2**31 - 1)), PASS, 'STAGE login fail -16'),
    # the same behind a damaged block, and under the names of other files
    ('pbkdf2-endless-second', E, {}, 'key', b'-----BEGIN ENCRYPTED PRIVATE KEY-----\nMAQwAgUA\n-----END ENCRYPTED PRIVATE KEY-----\n'
     + pbes2(PBKDF2, number(2**31 - 1)), PASS, 'STAGE login fail -16'),
    ('pbkdf2-endless-as-plain', E, {}, 'key', pbes2(PBKDF2, number(2**31 - 1)).replace(b'ENCRYPTED ', b''), PASS, 'STAGE login fail -16'),
    ('pbkdf2-endless-as-rsa', E, {}, 'key', pbes2(PBKDF2, number(2**31 - 1)).replace(b'ENCRYPTED', b'RSA'), PASS, 'STAGE login fail -16'),
    ('plain-key-first', E, {}, 'key', pem(RSA, PKCS8) + pem(RSA, PKCS8, PASS), None, 'STAGE login ok'),
    ('bcrypt-endless', E, {}, 'key', keygen('aes256-ctr', 2**20), PASS, 'STAGE login fail -16'),
    ('scrypt-normal', E, {}, 'key', pbes2(SCRYPT, number(16384), number(8), number(1)), PASS, 'STAGE login fail -48'),
    ('scrypt-endless', E, {}, 'key', pbes2(SCRYPT, number(65536), number(1), number(65536)), PASS, 'STAGE login fail -16'),
    # more memory than OpenSSL takes for it: also no fault of the passphrase, and no question for one
    ('scrypt-memory', E, {}, 'key', pbes2(SCRYPT, number(2**18), number(8), number(1)), PASS, 'STAGE login fail -16'),
    ('scrypt-memory-no-pass', E, {}, 'key', pbes2(SCRYPT, number(2**18), number(8), number(1)), None, 'STAGE login fail -16'),
    ('pkcs12-normal', E, {}, 'key', pkcs8(SHA1_3DES, der(4, b'saltsalt'), number(1000)), PASS, 'STAGE login fail -48'),
    ('pkcs12-endless', E, {}, 'key', pkcs8(SHA1_3DES, der(4, b'saltsalt'), number(2**31 - 1)), PASS, 'STAGE login fail -16'),
    # an encryption this OpenSSL does not have: no passphrase helps
    ('pkcs12-rc2', E, {}, 'key', pkcs8(SHA1_RC2, der(4, b'saltsalt'), number(1000)), PASS, 'STAGE login fail -16'),
    ('pbes1-md5-des', E, {}, 'key', pkcs8(MD5_DES, der(4, b'saltsalt'), number(1000)), PASS, 'STAGE login fail -16'),
    # a wrong passphrase is a failure of the key (-16 file, -48 ...), never of the server (-18)
    ('wrong-pass-pkcs8', E, {}, 'key', pem(RSA, PKCS8, PASS), b'no', 'STAGE login fail -48'),
    ('no-pass-pkcs8', E, {}, 'key', pem(RSA, PKCS8, PASS), None, 'STAGE login fail -48'),
    ('wrong-pass-openssh', E, {}, 'key', pem(EDD, OPENSSH, PASS), b'no', 'STAGE login fail -48'),
    ('no-pass-openssh', E, {}, 'key', pem(EDD, OPENSSH, PASS), None, 'STAGE login fail -48'),
    ('wrong-pass-pem', E, {}, 'key', pem(RSA, PEM, PASS), b'no', 'STAGE login fail -48'),
    ('no-pass-pem', E, {}, 'key', pem(ECD, PEM, PASS), None, 'STAGE login fail -48'),
]


def main():
    exe, part = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else ''
    failed = 0
    with tempfile.TemporaryDirectory(prefix='matrix572_') as folder:
        rows = [r for r in ROWS if part in r[0]]
        for name, hosts, opts, op, key, password, want in rows:
            listener = socket.socket()
            listener.bind(('127.0.0.1', 0))
            listener.listen(1)
            threading.Thread(target=serve, args=(listener, hosts, opts), daemon=True).start()
            args = [exe, str(listener.getsockname()[1]), op]
            if key:
                path = os.path.join(folder, name)
                with open(path, 'wb') as f:
                    f.write(key)
                args += [path] + ([password.decode()] if password else [])
            # library572.py: a configuration file for the client only, the server's Python has an OpenSSL of its own
            env = dict(os.environ, OPENSSL_CONF=os.environ['TC572_CONF'], OPENSSL_ia32cap='0:0') if 'TC572_CONF' in os.environ else None
            r = subprocess.run(args, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
            listener.close()
            out = r.stdout.decode('latin-1')
            ok = want in out and r.returncode == 0
            failed += not ok
            lines = [x for x in out.splitlines() if x.startswith(('AGREED', 'STAGE', '[', 'HEAP bad'))]
            told = [x for x in lines if ' fail ' in x or x.startswith('[')] or [x for x in lines if want in x] or lines[:1]
            print('%s %-30s exit %d  %s' % ('PASS' if ok else 'FAIL', name, r.returncode, '; '.join(told)[:170]))
    print('TOTAL: %d of %d rows passed' % (len(rows) - failed, len(rows)))
    return failed != 0


if __name__ == '__main__':
    import logging
    logging.disable(logging.CRITICAL)
    sys.exit(main())
