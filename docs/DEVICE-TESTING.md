# Device-to-device testing

## Overnight mixed-direction soak

For the default two-node test setup, connect stock port 1 (output) to development port 1
(input), and development port 2 (output) to stock port 2 (input). The defaults
expect stock `10.0.0.235` on Art-Net addresses 0 (output) and 1 (input), and
development `2.1.2.10` on addresses 42 (input) and 43 (output). Development
port 1 must forward to this computer at `2.1.2.3`. Keep the network paths
isolated, and ensure no two outputs drive one DMX cable. Stop QLC or other
applications using UDP port 6454 on this computer.

Run from the project directory, keeping the computer awake and both network
interfaces connected:

```sh
python3 scripts/soak-mixed.py --log soak-results.jsonl
```

The test runs until Ctrl+C and appends JSON records to the log; choose a new
filename for a separate run. It reports every minute and prints and saves a
final report when stopped normally with Ctrl+C or SIGTERM. A forced kill or
power loss can prevent the final report, but prior logged reports remain. Use
`--help` to see address, universe, interval and optional duration overrides.
The script uses Python's standard library and makes read-only management API
requests; it does not change node settings. It does not currently support an
authenticated management API.

The script sends distinct full 512-channel test patterns in both directions,
alternating every 10 seconds to reveal stale data. It checks the advertised
stock port configuration and development settings before sending test levels,
but cannot verify cabling or network isolation. The lights connected to these
outputs would follow the test levels, and both outputs may hold their last
levels after stopping. Run only on an isolated test setup.

In reports, suffix `1` means stock output → development input, and `2` means
development output → stock input. `sent` counts generated network packets;
`received`, `matched`, `mismatch`, and `transition` count observed forwarded
frames after a three-second warm-up. Transition frames contain the preceding
pattern within two seconds of a pattern change; other unexpected data counts
as a mismatch. Different frame and packet rates are normal. The device counters
are differences from the preflight diagnostics sample, with resets and HTTP
errors recorded; the last sample can be up to one polling interval old. The
minimum sampled RAM gap and maximum lwIP and C runtime heap values are sampled firmware
high-water metrics that may include earlier activity, and do not prove
worst-case memory headroom. `max_silence_seconds` includes the final period
without an observed frame. These observations do not establish loss-free
transport or physical DMX timing compliance.


`scripts/check-dual-dmx.py` sends a different, repeating 512-channel ArtDmx pattern to each of two universes and checks frames forwarded by the receiving node. Before running it, establish the direction and universe on every physical port and confirm the two network paths cannot feed a loop. Do not connect two enabled outputs to the same DMX cable.

For example, with the stock unit at `10.0.0.235` outputting universes 0 and 1 into development inputs forwarding universes 42 and 43 to `2.1.2.3`:

```sh
python3 scripts/check-dual-dmx.py --send-target 10.0.0.235 \
  --listen-address 2.1.2.3 --receive-source 2.1.2.10 \
  --send-universes 0 1 --receive-universes 42 43
```

Specify the opposite node, local interface, source address and universe mapping when testing in reverse. The check requires at least one full match per port and reports all captures and matches; unmatched frames can include a prior held value while the new source takes effect. Packet counts are observations, not a measure of loss-free operation, and this check does not measure DMX waveform timing.
