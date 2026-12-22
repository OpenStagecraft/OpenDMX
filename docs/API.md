# Management HTTP API

This API describes OpenDMXNode 0.1.0-alpha.2. It may change between pre-releases. Requests go to the node's HTTP address, for example `http://2.1.2.10`. It is not the Art-Net or sACN lighting protocol: use those protocols to send or receive live lighting data.

**Security:** HTTP provides no encryption. A password-derived key sent in a header is a reusable credential: anyone who can observe it can replay it. Use a trusted, isolated management network and a password not used elsewhere. Read-only GET endpoints remain accessible when password protection is on. The physical web-lock switch can also reject changes. Never put the key in a URL or logs.

## Requests and authentication

Every POST requires `X-OpenDMX-Request: 1`, even if password protection is disabled. If password protection is enabled, every POST also requires `X-OpenDMX-Key` containing exactly 64 hexadecimal characters representing the 32-byte derived key. Derive it as follows:

1. GET `/api/security.json`. If `enabled` is false, omit the key. If true, confirm `scheme` is `1` and parse `salt` as 16 hexadecimal bytes.
2. Compute PBKDF2-HMAC-SHA256 over the UTF-8 password using that salt, the returned `iterations` count and a 32-byte output. Hex-encode the result for the header. Treat it like the password itself.
3. Optionally POST an empty body to `/api/auth-check` with both headers to verify the credential. An unlock is not a server session: send the key on every later POST. Derive again when the salt changes.

Example that reads a password without echo and checks it, using Python's standard library:

```python
import getpass, hashlib, json, urllib.request

base = 'http://2.1.2.10'
client = urllib.request.build_opener(urllib.request.ProxyHandler({}))
with client.open(base + '/api/security.json', timeout=5) as response:
    security = json.load(response)
headers = {'X-OpenDMX-Request': '1'}
if security['enabled']:
    if security['scheme'] != 1:
        raise RuntimeError('Unsupported password scheme')
    password = getpass.getpass('Node password: ').encode('utf-8')
    key = hashlib.pbkdf2_hmac('sha256', password, bytes.fromhex(security['salt']),
                              security['iterations'], dklen=32)
    headers['X-OpenDMX-Key'] = key.hex()
request = urllib.request.Request(base + '/api/auth-check', data=b'', headers=headers)
with client.open(request, timeout=5) as response:
    print(json.load(response)['message'])
```

The current scheme uses 600,000 iterations, but clients should use the value returned by the node. A failed or unauthenticated POST can return an HTTP error or close the connection; do not rely on a particular rejection status. Successful JSON responses have `ok: true` and a message. Successful live scene, password, port, name and static-network saves have `restart: false`; a static-network change also has `reconnect: true`. DHCP-mode transitions, firmware updates and explicit reboot schedule a restart. Config and firmware operations can temporarily stop HTTP service or change the node address. On errors or disconnects, re-read state before retrying: the save may already have succeeded. Do not issue concurrent writes.

## Read-only endpoints

All are GET requests and require no password:

| Path | Response |
| --- | --- |
| `/api/config.json` | Board and firmware version; saved name, addressing `mode`, `dhcp`, `ip`, `mask`, `gateway`; current and calculated automatic addresses, and `artpoll` (0 off, 1 legacy broadcast discovery). Mode: 0 custom, 1 DHCP, 2 automatic 2/8, 3 automatic 10/8. |
| `/api/ports.json` | `ready`, `locked`, actual output `ports`, `input_active`, per-port `applying` flags, and saved `settings` for both ports. While `applying` is true, a port transition is being retried and its new mode is not yet active. Port arrays are zero-indexed: 0 is port 1. Active input routes are reflected by `input_active`, even when output `ports[].protocol` is 0. |
| `/api/diagnostics.json` | Uptime, reset/watchdog, link/PHY, memory, packet and per-port input/output counters. `inputs[].send_failures_offline` is the subset of send failures observed while the interface was down, unlinked or lacked an IPv4 address; it records correlation, not the exact UDP error. `c_heap_committed`, `c_heap_peak`, `c_heap_limit` and `c_heap_failures` describe the C runtime program break in bytes and rejected requests, independently of lwIP's heap. Committed bytes can include freed blocks retained for reuse; they are not live allocations. The sampled RAM gap is not a worst-case free-memory measurement. |
| `/api/identify.json` | Temporary identification light state in `active`. |
| `/api/security.json` | `enabled`, hexadecimal `salt`, `iterations` and `scheme`; it does not return the password or verifier. |
| `/api/scene0.bin`, `/api/scene1.bin` | Exactly 512 raw channel bytes for the saved scene; no DMX start code. |

## Scene and maintenance POSTs

All require the headers above; bodies are raw bytes unless otherwise noted.

| Path | Body | Behavior |
| --- | --- | --- |
| `/api/capture0`, `/api/capture1` | Empty | Save the latest DMX input or network output source levels for the port. A source frame must have been received in its current direction. The last frame can be stale after signal loss. Output capture uses network source levels before switch/loss overrides. Saves without restarting; DMX pauses during Flash writes. |
| `/api/scene0`, `/api/scene1` | Exactly 512 channel bytes, no start code | Save manual scene values and apply an active scene recall without restarting. |
| `/api/identify` | One ASCII byte: `1` on or `0` off | Change the identification light immediately; no flash write, DMX pause or restart. The state resets on restart. |
| `/api/reboot` | Empty | Schedule a restart. |
| `/api/firmware` | Complete `.odn` update file | Validate and stage firmware, then restart to install. The image has a CRC, not a signature. |
| `/api/auth-check` | Empty | Check authorization; no write or restart. |

## Configuration POSTs

`/api/config` accepts an ASCII `key=value&...` body, up to 320 bytes, containing `name`, `dhcp`, `ip`, `mask` and `gateway`, and optionally `mode` and `artpoll`. When `artpoll` is omitted, its existing setting is preserved. `artpoll=1` sends periodic subnet-directed ArtPoll packets and broadcast copies of ArtPollReply, in addition to standard unicast replies; it defaults to 0. Broadcast replies are legacy behavior and do not comply with Art-Net 4. The node does not use replies to build an automatic subscriber list. No URL percent-decoding is implemented. Name is 1–23 ASCII letters, digits or hyphens, with no leading or trailing hyphen. `dhcp` is 0 or 1 and must agree with mode 1. Modes are 0 custom, 1 DHCP, 2 automatic 2/8, 3 automatic 10/8. Supply dotted-decimal addresses even when a non-custom mode is selected; `0.0.0.0` may be used for unused fields. A name-only save applies live. Static-to-static changes apply after a short delay and return `reconnect: true`; reconnect at the chosen custom or automatic address. Switching to or from DHCP currently restarts.

`/api/ports` uses the same ASCII format and must include all ten fields for **both** zero-indexed ports (`p0...` and `p1...`); partial updates and repeated fields are rejected. Read `/api/ports.json` first and preserve settings not being changed.

| Suffix | Meaning |
| --- | --- |
| `p` | Protocol: 0 disabled, 1 Art-Net, 2 sACN. |
| `u` | Universe: Art-Net 0–32767, sACN 1–63999. |
| `d` | Direction: 0 input, 1 output. |
| `m` | Merge: 0 HTP, 1 LTP. sACN requires 0. |
| `l` | Loss: 0 hold, 1 blackout, 2 saved scene. |
| `t` | Loss timeout in milliseconds, 100–86400000. |
| `s` | Switch action: 0 none, 1 input override, 2 output override, 3 blackout, 4 test, 5 scene, 6 identify, 7 web lock. |
| `a` | Input destination IPv4. For Art-Net input, a unicast address selects unicast; `255.255.255.255` is the explicit legacy-broadcast selector and sends to the current subnet-directed broadcast, not the literal limited broadcast. For sACN input, `0.0.0.0` selects multicast. |
| `c` | Output channels, 1–512. |
| `r` | Output refresh interval in microseconds, 25000–1000000. |

Example body: `p0p=1&p0u=42&p0m=0&p0l=0&p0t=2500&p0s=0&p0d=0&p0a=2.1.2.3&p0c=512&p0r=25000&p1p=1&p1u=43&p1m=0&p1l=0&p1t=2500&p1s=0&p1d=1&p1a=0.0.0.0&p1c=512&p1r=25000`.

Legacy ArtDmx broadcast is not Art-Net 4 compliant and can create feedback loops. It requires a connected IPv4 subnet with a valid directed broadcast; /31 and /32 have no usable subnet broadcast. The broadcast destination follows live network changes.

Before changing a physical port to output, ensure the connected port is not also driving the cable and avoid feedback loops. Some combinations, including two sACN inputs sharing a universe, are rejected. A successful port configuration save normally applies live and returns `restart: false`. Routing changes are asynchronous; poll `applying` until the relevant flags clear. A failure to initialize the live reconfiguration path falls back to a restart.

## Password management POST

`/api/security` accepts one byte `0x00` to disable password protection, or 49 bytes `0x01 || salt[16] || derived_key[32]` to enable or change it. Generate a new random nonzero salt, derive the 32-byte key using scheme 1 and the iteration count from `/api/security.json`, and use the *current* key in `X-OpenDMX-Key` if protection was already enabled. The payload contains a reusable credential and is exposed on HTTP. A successful change applies without a restart and returns `restart: false`; re-read the salt afterward. Factory reset removes the password. Password settings can also revert to an older record after Flash fallback or be bypassed by older firmware or SWD access.

## Developer-only telemetry

Build with `ODN_DEBUG` (the `artnet_dmx2_debug` environment for ArtNet-DMX2) to enable `GET /api/debug.json`. It is read-only and, like other read-only endpoints, does not require the optional password. The normal build does not provide this endpoint. It returns the pbuf pool's current use, lifetime high-water mark and allocation errors; sampled Ethernet descriptor peaks; and active input ports' queue peak and raw UART flag counts. Raw framing flags can include valid BREAK handling and are not a count of malformed DMX frames. Input counters reset on port restart and descriptor peaks are only sampled. See [device testing](DEVICE-TESTING.md#developer-telemetry) for semantics and the optional soak flag.
