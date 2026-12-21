#!/usr/bin/env python3
"""Run a mixed-direction Art-Net/DMX soak until interrupted."""
import argparse
import collections
import datetime
import json
import select
import signal
import socket
import sys
import threading
import time
import urllib.request

ARTNET_PORT = 6454
PATTERNS = [bytes((i * 17 + 3) % 256 for i in range(512)),
            bytes((i * 29 + 11) % 256 for i in range(512))]
INVERTED = [bytes(255 - level for level in pattern) for pattern in PATTERNS]
POLL = b'Art-Net\0\x00\x20\x00\x0e\x00\x00'
COUNTERS = ('rx_frames', 'tx_frames', 'rx_dropped', 'tx_busy', 'phy_symbol_errors',
            'artnet_packets', 'artnet_rejected', 'sacn_packets', 'sacn_rejected', 'lwip_heap_errors', 'c_heap_failures')
INPUT_COUNTERS = ('frames', 'invalid', 'uart_errors', 'overflows', 'forwarded',
                  'send_failures', 'send_failures_offline')


def ip_address(value):
    try:
        socket.inet_pton(socket.AF_INET, value)
    except OSError as error:
        raise argparse.ArgumentTypeError('Expected an IPv4 address') from error
    return value


def universe(value):
    try:
        n = int(value)
    except ValueError as error:
        raise argparse.ArgumentTypeError('Expected an Art-Net universe') from error
    if not 0 <= n <= 32767:
        raise argparse.ArgumentTypeError('Art-Net universe must be between 0 and 32767')
    return n


def artdmx(address, sequence, levels):
    return (b'Art-Net\0\x00\x50\x00\x0e' + bytes((sequence, 0)) +
            address.to_bytes(2, 'little') + b'\x02\x00' + levels)


def read_json(client, base, path, timeout):
    start = time.monotonic()
    with client.open(base + path, timeout=timeout) as response:
        result = json.load(response)
    return result, time.monotonic() - start


def validate_development(ports, args):
    if not ports.get('ready') or any(ports.get('applying', [])):
        raise ValueError('Development ports are not ready or are applying settings')
    settings, active = ports.get('settings', []), ports.get('input_active', [])
    if len(settings) != 2 or len(active) != 2 or len(ports.get('ports', [])) != 2:
        raise ValueError('Expected two development ports')
    a, b = settings
    if not (active[0] and a['protocol'] == 1 and a['universe'] == args.dev_input_universe and
            a['input_destination'] == args.local_ip):
        raise ValueError('Development port 1 must be the specified Art-Net input, forwarding to --local-ip')
    if not (not active[1] and ports['ports'][1]['protocol'] == 1 and
            ports['ports'][1]['universe'] == args.dev_output_universe and b['slots'] == 512):
        raise ValueError('Development port 2 must be the specified 512-channel Art-Net output')
    if any(p['switch_action'] in (1, 2) for p in settings):
        raise ValueError('Disable physical direction override actions before running the soak')
    if any(p['switch_action'] in (3, 4, 5) and ports['ports'][i].get('switch_active')
           for i, p in enumerate(settings)):
        raise ValueError('Release active test, blackout or scene switches before running the soak')


def check_stock(sock, args):
    sock.sendto(POLL, (args.stock_ip, ARTNET_PORT))
    deadline = time.monotonic() + args.timeout
    while time.monotonic() < deadline:
        ready, _, _ = select.select([sock], [], [], max(0, deadline - time.monotonic()))
        if not ready:
            break
        packet, source = sock.recvfrom(2048)
        if source[0] != args.stock_ip or len(packet) < 207 or packet[:10] != b'Art-Net\0\x00\x21':
            continue
        # Some stock firmware reports NumPorts=1 while describing both ports below.
        net = packet[18] & 0x7f
        subnet = packet[19] & 0x0f
        out = (net << 8) | (subnet << 4) | (packet[190] & 0x0f)
        incoming = (net << 8) | (subnet << 4) | (packet[187] & 0x0f)
        if (packet[174] & 0xc0) != 0x80 or (packet[175] & 0xc0) != 0x40:
            raise ValueError('Stock port 1 must advertise output and stock port 2 input')
        if out != args.stock_output_universe or incoming != args.stock_input_universe:
            raise ValueError(f'Stock node advertises port addresses {out}/{incoming}, not the requested addresses')
        return
    raise ValueError('No stock-node ArtPollReply received; check its address, direction and network')


def counters(snapshot):
    values = {key: snapshot[key] for key in COUNTERS if isinstance(snapshot.get(key), int)}
    for index, item in enumerate(snapshot.get('inputs', [])):
        for key in INPUT_COUNTERS:
            if isinstance(item.get(key), int):
                values[f'input{index + 1}.{key}'] = item[key]
    for index, value in enumerate(snapshot.get('missed_refreshes', [])):
        if isinstance(value, int):
            values[f'port{index + 1}.missed_refreshes'] = value
    return values


def main():
    parser = argparse.ArgumentParser(description=__doc__, epilog=(
        'Requires stock port 1 output to development port 1 input, and development port 2 output '
        'to stock port 2 input. Confirm cabling, switch settings and network isolation; do not '
        'connect two driven outputs or create a feedback loop. Press Ctrl+C for the final report.'))
    parser.add_argument('--dev-ip', type=ip_address, default='2.1.2.10')
    parser.add_argument('--stock-ip', type=ip_address, default='10.0.0.235')
    parser.add_argument('--local-ip', type=ip_address, default='2.1.2.3', help='development input forwarding destination')
    parser.add_argument('--stock-output-universe', type=universe, default=0)
    parser.add_argument('--stock-input-universe', type=universe, default=1)
    parser.add_argument('--dev-input-universe', type=universe, default=42)
    parser.add_argument('--dev-output-universe', type=universe, default=43)
    parser.add_argument('--interval-ms', type=float, default=25, help='source packet interval, default 25 ms')
    parser.add_argument('--poll-seconds', type=float, default=10, help='read-only diagnostics interval, default 10 s')
    parser.add_argument('--report-seconds', type=float, default=60, help='progress interval, default 60 s')
    parser.add_argument('--timeout', type=float, default=5, help='HTTP and stock preflight timeout in seconds')
    parser.add_argument('--duration-seconds', type=float, help='optional timed run; default runs until interrupted')
    parser.add_argument('--log', help='append JSON-line reports to this file as well as printing them')
    parser.add_argument('--debug-telemetry', action='store_true', help='poll developer-only /api/debug.json (requires a debug build)')
    args = parser.parse_args()
    if not 25 <= args.interval_ms <= 1000 or args.poll_seconds < 1 or args.report_seconds < 1 or args.timeout <= 0:
        parser.error('interval must be 25–1000 ms; poll/report intervals must be at least 1 second and timeout positive')
    if args.duration_seconds is not None and args.duration_seconds <= 0:
        parser.error('duration must be positive')
    if args.dev_ip == args.stock_ip:
        parser.error('development and stock node addresses must be different')
    if (args.dev_input_universe == args.stock_output_universe or
            args.stock_input_universe == args.dev_output_universe):
        parser.error('forwarded and source universes must differ on each path to prevent feedback')
    client = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    base = 'http://' + args.dev_ip
    log = None
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        if args.log:
            log = open(args.log, 'a', encoding='utf-8', buffering=1)
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
        sock.bind(('0.0.0.0', ARTNET_PORT))
        ports, _ = read_json(client, base, '/api/ports.json', args.timeout)
        validate_development(ports, args)
        config, _ = read_json(client, base, '/api/config.json', args.timeout)
        baseline, _ = read_json(client, base, '/api/diagnostics.json', args.timeout)
        debug_baseline = read_json(client, base, '/api/debug.json', args.timeout)[0] if args.debug_telemetry else None
        check_stock(sock, args)
    except (OSError, ValueError, KeyError, json.JSONDecodeError) as error:
        sock.close()
        if log:
            log.close()
        print(f'Preflight failed: {error}. No test traffic was sent.', file=sys.stderr)
        return 2

    stopped = threading.Event()
    lock = threading.Lock()
    totals = collections.Counter()
    interval = collections.Counter()
    diagnostic = {'baseline': baseline, 'latest': baseline, 'resets': 0, 'counter_decreases': 0,
                  'deltas': collections.Counter(), 'minimum_sampled_gap': baseline.get('sampled_ram_gap'),
                  'maximum_lwip_heap': baseline.get('lwip_heap_peak'),
                  'maximum_c_heap': baseline.get('c_heap_peak'), 'polls': 0,
                  'http_errors': collections.Counter(), 'max_http_seconds': 0.0}
    if args.debug_telemetry:
        diagnostic['debug_baseline'] = debug_baseline
        diagnostic['debug_latest'] = debug_baseline
    previous = baseline
    started = time.monotonic()
    warmup_until = started + 3.0
    last_frame = [None, None]
    max_gap = [0.0, 0.0]
    send_errors = collections.Counter()
    sender = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    old_handlers = {}

    def output(record):
        record['time'] = datetime.datetime.now().astimezone().isoformat(timespec='seconds')
        line = json.dumps(record, sort_keys=True)
        print(line, flush=True)
        if log:
            log.write(line + '\n')

    def send_loop():
        sequence = 1
        while not stopped.is_set():
            patterns = INVERTED if int((time.monotonic() - started) / 10) % 2 else PATTERNS
            for index, (target, address) in enumerate(((args.stock_ip, args.stock_output_universe),
                                                       (args.dev_ip, args.dev_output_universe))):
                try:
                    sender.sendto(artdmx(address, sequence, patterns[index]), (target, ARTNET_PORT))
                    with lock:
                        totals[f'sent{index + 1}'] += 1
                        interval[f'sent{index + 1}'] += 1
                except OSError as error:
                    with lock:
                        send_errors[f'{type(error).__name__}: {error}'] += 1
            sequence = sequence % 255 + 1
            stopped.wait(args.interval_ms / 1000)

    def monitor():
        nonlocal previous
        while not stopped.wait(args.poll_seconds):
            try:
                current, elapsed = read_json(client, base, '/api/diagnostics.json', args.timeout)
                with lock:
                    diagnostic['polls'] += 1
                    diagnostic['max_http_seconds'] = max(diagnostic['max_http_seconds'], elapsed)
                    if current.get('uptime_ms', 0) < previous.get('uptime_ms', 0):
                        diagnostic['resets'] += 1
                        diagnostic['deltas'].update(counters(current))
                    else:
                        old, new = counters(previous), counters(current)
                        for key in old.keys() & new.keys():
                            if new[key] >= old[key]:
                                diagnostic['deltas'][key] += new[key] - old[key]
                            else:
                                diagnostic['counter_decreases'] += 1
                    previous = current
                    diagnostic['latest'] = current
                    gap, peak = current.get('sampled_ram_gap'), current.get('lwip_heap_peak')
                    if isinstance(gap, int):
                        old_gap = diagnostic['minimum_sampled_gap']
                        diagnostic['minimum_sampled_gap'] = gap if old_gap is None else min(old_gap, gap)
                    if isinstance(peak, int):
                        old_peak = diagnostic['maximum_lwip_heap']
                        diagnostic['maximum_lwip_heap'] = peak if old_peak is None else max(old_peak, peak)
                    c_peak = current.get('c_heap_peak')
                    if isinstance(c_peak, int):
                        old_peak = diagnostic['maximum_c_heap']
                        diagnostic['maximum_c_heap'] = c_peak if old_peak is None else max(old_peak, c_peak)
            except Exception as error:
                with lock:
                    diagnostic['http_errors'][type(error).__name__] += 1
            if args.debug_telemetry:
                try:
                    debug_current, _ = read_json(client, base, '/api/debug.json', args.timeout)
                    with lock:
                        diagnostic['debug_latest'] = debug_current
                except Exception as error:
                    with lock:
                        diagnostic['http_errors']['debug:' + type(error).__name__] += 1

    def signal_stop(signum, frame):
        del signum, frame
        stopped.set()

    for signum in (signal.SIGINT, signal.SIGTERM):
        old_handlers[signum] = signal.signal(signum, signal_stop)
    output({'event': 'start', 'version': config.get('version'), 'dev_ip': args.dev_ip,
            'stock_ip': args.stock_ip, 'warmup_seconds': 3, 'report_seconds': args.report_seconds,
            'message': 'Sending test levels to both paths. Stop with Ctrl+C; outputs may hold the final levels.'})
    send_thread = threading.Thread(target=send_loop, name='artnet-sender')
    monitor_thread = threading.Thread(target=monitor, name='diagnostics')
    send_thread.start(); monitor_thread.start()
    next_report = started + args.report_seconds
    try:
        while not stopped.is_set():
            now = time.monotonic()
            if args.duration_seconds is not None and now - started >= args.duration_seconds:
                break
            ready, _, _ = select.select([sock], [], [], min(.2, max(0, next_report - now)))
            if ready:
                packet, source = sock.recvfrom(2048)
                now = time.monotonic()
                if now >= warmup_until and len(packet) >= 18 and packet[:10] == b'Art-Net\0\x00\x50':
                    address = int.from_bytes(packet[14:16], 'little')
                    index = (0 if source[0] == args.dev_ip and address == args.dev_input_universe else
                             1 if source[0] == args.stock_ip and address == args.stock_input_universe else -1)
                    if index >= 0:
                        reference = last_frame[index] if last_frame[index] is not None else warmup_until
                        max_gap[index] = max(max_gap[index], now - reference)
                        last_frame[index] = now
                        complete = int.from_bytes(packet[16:18], 'big') == 512 and len(packet) >= 530
                        inverted = int((now - started) / 10) % 2
                        expected = (INVERTED if inverted else PATTERNS)[index]
                        previous_pattern = (PATTERNS if inverted else INVERTED)[index]
                        valid = complete and packet[18:530] == expected
                        transition = (complete and not valid and (now - started) % 10 < 2 and
                                      packet[18:530] == previous_pattern)
                        with lock:
                            totals[f'received{index + 1}'] += 1
                            totals[f'matched{index + 1}'] += int(valid)
                            totals[f'transition{index + 1}'] += int(transition)
                            totals[f'mismatch{index + 1}'] += int(not valid and not transition)
                            interval[f'received{index + 1}'] += 1
                            interval[f'matched{index + 1}'] += int(valid)
                            interval[f'transition{index + 1}'] += int(transition)
                            interval[f'mismatch{index + 1}'] += int(not valid and not transition)
            if time.monotonic() >= next_report:
                with lock:
                    output({'event': 'minute', 'elapsed_seconds': round(time.monotonic() - started, 1),
                            'interval': dict(interval), 'totals': dict(totals),
                            'diagnostic_deltas': dict(diagnostic['deltas']),
                            'http_errors': dict(diagnostic['http_errors']), 'send_errors': dict(send_errors),
                            'device_resets': diagnostic['resets'],
                            'current_silence_seconds': [round(max(0, time.monotonic() - (t or warmup_until)), 3) for t in last_frame],
                            'minimum_sampled_gap': diagnostic['minimum_sampled_gap'],
                            'maximum_lwip_heap': diagnostic['maximum_lwip_heap'],
                            'maximum_c_heap': diagnostic['maximum_c_heap'],
                            **({'debug': diagnostic.get('debug_latest')} if args.debug_telemetry else {})})
                    interval.clear()
                next_report = time.monotonic() + args.report_seconds
    finally:
        stopped.set(); send_thread.join(); monitor_thread.join(); sender.close(); sock.close()
        for signum, handler in old_handlers.items(): signal.signal(signum, handler)
        now = time.monotonic()
        for i in range(2):
            reference = last_frame[i] if last_frame[i] is not None else warmup_until
            if now > reference: max_gap[i] = max(max_gap[i], now - reference)
        with lock:
            output({'event': 'final', 'elapsed_seconds': round(now - started, 1), 'totals': dict(totals),
                    'max_silence_seconds': [round(x, 3) for x in max_gap],
                    'send_errors': dict(send_errors), 'diagnostics': {**diagnostic,
                        'deltas': dict(diagnostic['deltas']), 'http_errors': dict(diagnostic['http_errors'])},
                    'limitations': 'Frame counts are observed at the workstation, not proof of loss-free transport or DMX waveform compliance. Sampled stack gap excludes C-heap use and can miss peaks.'})
        if log: log.close()
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
