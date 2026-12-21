#!/usr/bin/env python3
"""Check generated static HTTP responses, including exact gzip contents."""
import gzip
import re
import subprocess
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
generated = Path(sys.argv[1]).read_text()

def array(name):
    match = re.search(r'static const unsigned char ' + name + r'\[\] = \{(.*?)\};', generated, re.S)
    assert match, name
    return bytes(int(x, 16) for x in re.findall(r'0x([0-9a-f]{2})', match.group(1)))

def check(name, expected_type, expected):
    header, body = array(name).split(b'\r\n\r\n', 1)
    lines = header.split(b'\r\n')
    assert lines[0] == b'HTTP/1.0 200 OK'
    fields = dict(line.split(b': ', 1) for line in lines[1:])
    assert fields[b'Content-Type'] == expected_type
    assert fields[b'Content-Encoding'] == b'gzip'
    assert fields[b'Vary'] == b'Accept-Encoding'
    assert int(fields[b'Content-Length']) == len(body)
    assert gzip.decompress(body) == expected

html = (root / 'webui/index.html').read_text(encoding='ascii')
before, rest = html.split('<script>', 1)
script, after = rest.split('</script>', 1)
minified = subprocess.run(['node', str(root / 'node_modules/terser/bin/terser'), '--compress', '--mangle'],
                         input=script, text=True, capture_output=True, check=True).stdout
check('page', b'text/html; charset=utf-8', (before + '<script>' + minified + '</script>' + after).encode('ascii'))
check('crypto_page', b'application/javascript', (root / 'webui/crypto-js.min.js').read_bytes())
header, body = array('error_page').split(b'\r\n\r\n', 1)
assert header.startswith(b'HTTP/1.0 406 Not Acceptable\r\n')
assert b'Content-Length: ' + str(len(body)).encode() + b'\r\n' in header + b'\r\n'
assert b'gzip' in body
print('Generated gzip assets and 406 response verified')
