"""Feature 550: the FTP server of feature 384 (127.0.0.1 only), answering slowly so that both wait
windows of the FTP client show: the reply to PASS comes after LOGIN seconds, a listing is sent in
pieces for LIST seconds. The password "wrong" is refused at once.

    python -I slowftp550.py ROOT PORT LOG LOGIN LIST
"""
import os
import sys
import time

here = os.path.dirname(os.path.abspath(__file__))
source = os.path.join(here, '..', '..', '384-ftp-joined-column', 'probe', 'ftpmini.py')
LOGIN, LIST = float(sys.argv[4]), float(sys.argv[5])
sys.argv = [source] + sys.argv[1:4]
base = {'__name__': 'ftpmini', '__file__': source}
with open(source, encoding='utf-8') as f:
    exec(compile(f.read(), source, 'exec'), base)


class Slow(base['Session']):
    def dispatch(self, verb, arg):
        if verb == 'PASS' and arg == 'wrong':
            self.reply('530 Login incorrect')
            return True
        if verb == 'PASS':
            time.sleep(LOGIN)
        if verb != 'LIST':
            return super().dispatch(verb, arg)
        self.reply('150 Here comes the listing')
        c = self.data_conn()
        for i in range(40):
            c.sendall(b'-rw-r--r-- 1 owner group %d May 04 10:20 file%03d.txt\r\n' % (1000 + i, i))
            time.sleep(LIST / 40)
        c.close()
        self.reply('226 Listing sent')
        return True


base['log']({'event': 'start'})
with base['Server'](('127.0.0.1', base['PORT']), Slow) as srv:
    srv.serve_forever()
