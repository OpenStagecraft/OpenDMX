#!/usr/bin/env python3
"""Check two one-way DMX paths using Art-Net on either side of two nodes."""
import argparse
import collections
import socket
import threading
import time


def universe(value):
    number = int(value)
    if not 0 <= number <= 32767:
        raise argparse.ArgumentTypeError('Art-Net universe must be between 0 and 32767')
    return number


def main():
    parser = argparse.ArgumentParser(description=__doc__, epilog=(
        'Connect each transmitting DMX port to a receiving port. Confirm directions and '
        'network routes prevent two outputs sharing a cable or forming a feedback loop.'))
    parser.add_argument('--send-target', required=True, help='Art-Net output node IPv4 address')
    parser.add_argument('--listen-address', required=True, help='local IPv4 address for forwarded Art-Net')
    parser.add_argument('--receive-source', help='accept forwarded Art-Net only from this IPv4 address')
    parser.add_argument('--send-universes', nargs=2, type=universe, required=True)
    parser.add_argument('--receive-universes', nargs=2, type=universe, required=True)
    parser.add_argument('--seconds', type=float, default=12)
    args = parser.parse_args()
    if not 1 <= args.seconds <= 3600 or len(set(args.send_universes)) != 2 or len(set(args.receive_universes)) != 2:
        parser.error('duration must be 1–3600 seconds and the two universes on each side must differ')

    patterns = [bytes((index * factor + offset) % 256 for index in range(512))
                for factor, offset in ((17, 3), (29, 11))]
    counts = collections.Counter()
    matches = collections.Counter()
    sender = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    receiver = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    receiver.bind((args.listen_address, 6454))
    receiver.settimeout(.2)
    stopped = threading.Event()
    send_error = []

    def transmit():
        sequence = 1
        try:
            while not stopped.is_set():
                for address, payload in zip(args.send_universes, patterns):
                    packet = (b'Art-Net\0\x00\x50\x00\x0e' + bytes((sequence, 0)) +
                              address.to_bytes(2, 'little') + b'\x02\x00' + payload)
                    sender.sendto(packet, (args.send_target, 6454))
                sequence = sequence % 255 + 1
                stopped.wait(.025)
        except OSError as error:
            send_error.append(error)
            stopped.set()

    worker = threading.Thread(target=transmit)
    worker.start()
    deadline = time.monotonic() + args.seconds
    try:
        while not stopped.is_set() and time.monotonic() < deadline:
            try:
                packet, source = receiver.recvfrom(2048)
            except socket.timeout:
                continue
            if args.receive_source and source[0] != args.receive_source:
                continue
            if len(packet) < 18 or packet[:10] != b'Art-Net\0\x00\x50':
                continue
            address = int.from_bytes(packet[14:16], 'little')
            if address not in args.receive_universes:
                continue
            counts[address] += 1
            length = int.from_bytes(packet[16:18], 'big')
            pattern = patterns[args.receive_universes.index(address)]
            if length == 512 and len(packet) >= 530 and packet[18:530] == pattern:
                matches[address] += 1
    finally:
        stopped.set()
        worker.join()
        sender.close()
        receiver.close()
    if send_error:
        raise SystemExit(f'Art-Net send failed: {send_error[0]}')
    for port, address in enumerate(args.receive_universes, 1):
        print(f'Port {port}, received universe {address}: {counts[address]} frames, '
              f'{matches[address]} full-pattern matches')
    print('Frames before the new pattern arrives may contain earlier levels; '
          'this check does not measure waveform timing or prove loss-free transport.')
    return 0 if all(matches[u] for u in args.receive_universes) else 1


if __name__ == '__main__':
    raise SystemExit(main())
