# SPDX-License-Identifier: GPL-2.0-or-later
"""Makes the fixture databases of gdrive532_probe.ps1 (Google Backup and Sync's sync_config.db).

    python -I mkdb532.py KIND DBFILE [FOLDER]

KIND: good  - table data with local_sync_root_path = \\\\?\\FOLDER (as the real client stored it)
      wal   - the same, the database in WAL mode (closed, no -wal file left)
      norow - the table without that record
      bad   - a SQLite header followed by garbage
"""
import os
import sqlite3
import sys

kind, db = sys.argv[1], sys.argv[2]
os.makedirs(os.path.dirname(db), exist_ok=True)
if kind == 'bad':
    with open(db, 'wb') as f:
        f.write(b'SQLite format 3\0' + bytes((i * 37 + 11) & 255 for i in range(8176)))
    sys.exit(0)
c = sqlite3.connect(db)
if kind == 'wal':
    c.execute('PRAGMA journal_mode=WAL')
c.execute('CREATE TABLE data (entry_key TEXT, data_key TEXT, data_value TEXT)')
c.execute("INSERT INTO data VALUES ('user_email', 'value', 'someone@example.com')")
if kind != 'norow':
    c.execute("INSERT INTO data VALUES ('local_sync_root_path', 'value', ?)", ('\\\\?\\' + sys.argv[3],))
c.commit()
c.close()
