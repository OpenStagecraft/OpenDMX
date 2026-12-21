#!/usr/bin/env python3
"""Check generated static HTTP responses, including exact gzip contents."""
import gzip
import hashlib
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
    decoded = gzip.decompress(body)
    if expected is not None:
        assert decoded == expected
    return decoded

html = (root / 'webui/index.html').read_text(encoding='ascii')
before, rest = html.split('<script>', 1)
script, after = rest.split('</script>', 1)
minified = subprocess.run(['node', str(root / 'node_modules/terser/bin/terser'), '--compress', '--mangle'],
                         input=script, text=True, capture_output=True, check=True).stdout
check('page', b'text/html; charset=utf-8', (before + '<script>' + minified + '</script>' + after).encode('ascii'))
crypto = check('crypto_page', b'application/javascript', None)
# Exercise the generated bundle in a browser-like JS context against known
# independent SHA-256 and PBKDF2-HMAC-SHA256 implementations.
js = r"""
const fs = require('fs'), vm = require('vm');
const ctx = {}; vm.createContext(ctx);
vm.runInContext(fs.readFileSync(0, 'utf8'), ctx);
const c = ctx.CryptoJS;
console.log(c.SHA256('OpenDMXNode').toString());
console.log(c.PBKDF2('test-password', c.enc.Hex.parse('000102030405060708090a0b0c0d0e0f'),
    {keySize: 8, iterations: 1000, hasher: c.algo.SHA256}).toString());
"""
result = subprocess.run(['node', '-e', js], input=crypto, capture_output=True, check=True).stdout.decode().splitlines()
assert result == [hashlib.sha256(b'OpenDMXNode').hexdigest(),
                  hashlib.pbkdf2_hmac('sha256', b'test-password', bytes(range(16)), 1000, 32).hex()]

header, body = array('error_page').split(b'\r\n\r\n', 1)
assert header.startswith(b'HTTP/1.0 406 Not Acceptable\r\n')
assert b'Content-Length: ' + str(len(body)).encode() + b'\r\n' in header + b'\r\n'
assert b'gzip' in body
print('Generated gzip assets and 406 response verified')
