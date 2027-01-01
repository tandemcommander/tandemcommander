# SPDX-License-Identifier: GPL-2.0-or-later
"""Feature 572: what the plug-in's SSH library can talk to, against a local paramiko server.

    python matrix572.py CLIENT_EXE [row name part]

CLIENT_EXE = hostile_packets.exe (HOSTILE_EXE_OUT=<file> src/plugins/sftp/test/run_hostile_packets.cmd);
it offers the algorithms of src/plugins/sftp/sshalgs.h and logs in by
libssh2_userauth_publickey_frommemory, as CSFTPSession::AuthenticateSteps does.
Every key is made by this run in a temporary folder that is removed at the end.
Exit: 0 = every row passed.
"""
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
    ('host-rsa-and-ed25519-as-0.8.0', ['rsa', 'ed25519'], {}, 'login', None, None, 'hostkey=rsa-sha2-'),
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
            r = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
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
