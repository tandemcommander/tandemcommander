# SPDX-License-Identifier: GPL-2.0-or-later
"""A correct SFTP server with random habits (feature 541): every transfer must end well.

    python random541.py CLIENT_EXE FIRST_SEED COUNT

CLIENT_EXE is hostile_packets.exe (set HOSTILE_EXE_OUT and run run_hostile_packets.cmd). Each seed
chooses cipher, key exchange, window, noise, pauses (one of them longer than the keepalive interval),
moments of new key exchanges and the client's keepalive. The content is compared at both ends.
"""
import concurrent.futures
import os
import random
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'src', 'plugins', 'sftp', 'test'))
import hostile_packets_server as h  # noqa: E402


def row(seed):
    r = random.Random(seed)
    up = r.random() < 0.65
    ciphers = [h.CHACHA, h.CTR]
    noises = [h.stderr_text, h.global_request, h.channel_request, h.ignored, h.request_failure]
    noise = r.choice(noises + [None])
    client = r.choice(['', ':ka=2', ':ka=2', ':ka=3', '-keepalive', ':ka=60'])
    # without a short keepalive interval the time-out (4 s) counts from the start of a call
    long_pause = 0 if client in ('', ':ka=60') else r.choice([0, 0, 2.3, 3.0])

    def mixed(self):
        if noise:
            for _ in range(r.randint(1, 4)):
                noise(self)
        if long_pause and not getattr(self, 'paused', False):
            self.paused = True
            h.time.sleep(long_pause)
    options = h.transfer(tuple(r.sample(range(1, 34), r.randint(0, 5))), r.choice(ciphers), r.choice(ciphers), noise=mixed,
                         window=r.choice([70000, 100000, 300000, 1 << 21]), pause=r.choice([0, 0, 0.05, 0.3]),
                         kex=r.choice(['ecdh-sha2-nistp256', h.G14, h.GEX]))
    name = 'upload' if up else 'download'
    return ('seed-%d' % seed, name + client, options, 'ok')


if __name__ == '__main__':
    exe, first, count = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    good = 0
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        for ok, name, _, problems, detail in pool.map(lambda s: h.run_row(exe, {}, row(s)), range(first, first + count)):
            good += ok
            if not ok:
                print('FAIL', name, row(int(name[5:]))[1], ', '.join(problems), '|', detail)
    print('TOTAL: %d of %d' % (good, count))
    sys.exit(good != count)
