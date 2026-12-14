"""Write crafted DBF fixtures for the DB Viewer record-bounds measurement (backlog item
db-viewer-reads-past-a-dbf-record-when-field-lengths-exceed). Usage: python make_dbf.py <out-folder>"""
import os
import struct
import sys


def hdr3(version, header_length, record_length, records=1, language=0):
    # DBFFILE_HDR: version, yr, mon, day, records(U32), header_length(U16), record_length(U16), 20 bytes rest
    h = struct.pack('<BBBBIHH', version, 126, 12, 13, records, header_length, record_length)
    h += b'\0' * 17 + bytes([language]) + b'\0' * 2
    assert len(h) == 32
    return h


def fld3(name, ftype, length, decimal=0):
    n = name.encode('ascii')[:10].ljust(11, b'\0')
    f = n + ftype.encode('ascii') + b'\0' * 4 + bytes([length, decimal]) + b'\0' * 14
    assert len(f) == 32
    return f


def dbf3(version, fields, record_length, records, header_length=None):
    body = b''.join(fld3(*f) for f in fields) + b'\x0d'
    if header_length is None:
        header_length = 32 + len(body)
    data = hdr3(version, header_length, record_length, len(records)) + body
    for r in records:
        data += r
    return data + b'\x1a'


def hdr7(header_length, record_length, records=1):
    h = struct.pack('<BBBBIHH', 0x04, 126, 12, 13, records, header_length, record_length)
    h += b'\0' * 2 + b'\0' * 2 + b'\0' * 12 + b'\0' * 2 + b'\0' * 2 + b'\0' * 32 + b'\0' * 4
    assert len(h) == 68, len(h)
    return h


def fld7(name, ftype, length, decimal=0):
    n = name.encode('ascii')[:31].ljust(32, b'\0')
    f = n + ftype.encode('ascii') + bytes([length, decimal]) + b'\0' * 13
    assert len(f) == 48, len(f)
    return f


def dbf2(fields, record_length, records):
    # DBF2FILE_HDR: version 2, records(U16), mon, day, yr, record_length(U16) = 8 bytes
    h = struct.pack('<BHBBBH', 0x02, len(records), 12, 13, 126, record_length)
    body = b''
    for name, ftype, length in fields:
        body += name.encode('ascii')[:10].ljust(11, b'\0') + ftype.encode('ascii') + bytes([length]) + b'\0\0' + b'\0'
    body += b'\x0d'
    body = body.ljust(32 * 16 + 1, b'\0')
    data = h + body
    for r in records:
        data += r
    return data + b'\x1a'


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    files = {}
    # control: a valid dBase III file, CHAR(10) + DATE(8) + NUM(5), record 1+10+8+5 = 24
    files['ok_dbase3.dbf'] = dbf3(0x03, [('NAME', 'C', 10), ('BORN', 'D', 8), ('QTY', 'N', 5)], 24,
                                  [b' ' + b'Alice     ' + b'20261213' + b'   42'])
    # a CHAR field of 200 bytes in a record of 2 bytes
    files['char_past_record.dbf'] = dbf3(0x03, [('NAME', 'C', 200)], 2, [b' X'])
    # Visual FoxPro: a CHAR field of 255 + 255 * 256 = 65535 bytes in a record of 2 bytes
    files['foxpro_char_64k.dbf'] = dbf3(0x30, [('NAME', 'C', 255, 255)], 2, [b' X'])
    # a DATE field declared 1 byte long at the end of a 2-byte record: GetCellText reads 8
    files['date_short.dbf'] = dbf3(0x03, [('BORN', 'D', 1)], 2, [b' 2'])
    # Visual FoxPro currency 'Y' declared 1 byte: GetCellText reads 8
    files['foxpro_cur_short.dbf'] = dbf3(0x30, [('PRICE', 'Y', 1)], 2, [b' 1'])
    # record size 0
    files['record_size_0.dbf'] = dbf3(0x03, [('F', 'C', 1)], 0, [b''])
    # header length shorter than header + terminator (underflow of the field count)
    files['header_short.dbf'] = dbf3(0x03, [('F', 'C', 1)], 2, [b' A'], header_length=10)
    # Visual dBase 7: a CHAR field of 200 bytes in a record of 2 bytes
    body7 = fld7('NAME', 'C', 200) + b'\x0d'
    files['dbase7_char_past_record.dbf'] = hdr7(68 + len(body7), 2) + body7 + b' X' + b'\x1a'
    # Visual dBase 7: header length below 68 + 1
    files['dbase7_header_short.dbf'] = hdr7(40, 2) + body7 + b' X' + b'\x1a'
    # Visual dBase 7 valid control: CHAR(4) + long 'I'(4), record 9
    body7ok = fld7('NAME', 'C', 4) + fld7('ID', 'I', 4) + b'\x0d'
    files['ok_dbase7.dbf'] = hdr7(68 + len(body7ok), 9) + body7ok + b' Bob ' + b'\x80\x00\x00\x07' + b'\x1a'
    # dBase II: a CHAR field of 200 bytes in a record of 2 bytes
    files['dbase2_char_past_record.dbf'] = dbf2([('NAME', 'C', 200)], 2, [b' X'])
    # dBase II valid control: CHAR(5), record 6
    files['ok_dbase2.dbf'] = dbf2([('NAME', 'C', 5)], 6, [b' Carol'])
    # dBase III+ with a memo field and its .dbt beside it: CHAR(5) + MEMO(10), record 16
    files['ok_memo.dbf'] = dbf3(0x83, [('NAME', 'C', 5), ('NOTE', 'M', 10)], 16,
                                [b' ' + b'Dave ' + b'         1'])
    dbt = bytearray(512)
    struct.pack_into('<I', dbt, 0, 2)  # next free block
    dbt[16] = 3                         # dBase III memo file
    files['ok_memo.dbt'] = bytes(dbt) + b'hello memo\x1a\x1a'.ljust(512, b'\0')
    for name, data in files.items():
        with open(os.path.join(out, name), 'wb') as f:
            f.write(data)
        print(name, len(data))


if __name__ == '__main__':
    main()
