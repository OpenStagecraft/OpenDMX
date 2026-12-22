# OpenDMXNode work list

The completed items record what has been done. Open items describe the remaining work for the current board.

## Completed

- [x] Review restart requirements and apply supported settings live; document remaining DHCP restart behavior in [RESTARTS.md](docs/RESTARTS.md).
- [x] Capture and save scenes without a restart. Input and output capture, persistence and active loss-scene updates were checked on earlier builds; the overnight run also included several saves on the newer build.
- [x] Verify flash-backed scenes and configuration after restarting and installing firmware. A manual 512-channel scene, an input capture, both port settings and the node name survived restart, SWD installation and a web update; the original scenes and name were restored and verified after another restart.
- [x] Document the management API, including password authentication, in [API.md](docs/API.md).
- [x] Assess the English-only language selector and remove it until translations exist.
- [x] Apply password changes live; target checks covered password setup, replacement, persistence, rejection and removal.
- [x] Characterize the observed startup forwarding failures: one restart showed all 61 during network unavailability. The precise UDP failure is not known.
- [x] Verify both switches identify themselves in the web interface when configured for that action.
- [x] Verify the Overview identification control operates the physical indicator light.
- [x] Use the updated gzip web interface in Chrome; no issues were reported during normal use.
- [x] Verify port 2 sACN input with a stock DMX source: 421 full-frame matches over 12 seconds. The reversed Art-Net mixed-direction paths also passed a 15-second test.
- [x] Run and review an overnight mixed-direction Art-Net soak: 9 h 21 min, with no unexpected mismatches or resets. Two UART errors remain unexplained; see [PROGRESS.md](PROGRESS.md).
- [x] Check network startup on the development unit: custom static and automatic 2/8 addressing passed earlier checks; DHCP obtained `10.0.0.225` and reacquired it after a restart. This does not establish automatic 10/8, DHCP-server outage recovery, or multicast behavior across address changes.
- [x] Establish model profiles, board-specific documentation and release packaging; releases provide a model ZIP and a separate `.odn` update. The GPL-3.0-or-later project license is selected.
- [x] Validate the alpha 3 release downloads: ZIP checksums passed, the separate `.odn` matched the ZIP, `install.hex` programmed and verified over SWD, and the `.odn` installed through the web API.
- [x] Document failed-update recovery using the board-specific SWD installation procedure, including the limitations of configuration recovery and hardware validation.
- [x] Retain the global Art-Net OEM code; no product-specific code is planned.
- [x] Set documentation publishing to releases and perform a requested Pages deployment.

## Open: current board

- [ ] **Investigate input UART errors and measure memory under load.** Two UART errors appeared early in the overnight run and did not recur. The developer telemetry build adds error-cause and buffer observations; validate it and exercise realistic network and management workloads. Heap and stack high-water observations do not establish worst-case limits.
- [ ] **Check remaining switch actions and transition failures.** Identify passed for both switches. Exercise blackout, scene recall, test and lock under traffic, including loss-scene overrides, and confirm failed direction/protocol transitions recover or provide clear guidance instead of remaining in `applying` indefinitely.
- [ ] **Finish distribution verification.** A fresh-toolchain alpha 3 rebuild and modified-libopencm3 build succeeded; the standalone update and installation image also passed on-device checks. Match linked Newlib objects to their source-level notices, review distribution terms and confirm the matching ZIP is clearly linked alongside each standalone `.odn`. See [THIRD-PARTY.md](docs/THIRD-PARTY.md).
- [ ] **Expand interoperability checks.** Legacy ArtDmx broadcast and directed ArtPoll/broadcast reply copies passed short local packet tests; restart persistence also passed; validate with additional legacy controllers and network configurations. Exercise additional controllers and source-merging cases and review applicable sACN behavior. Oscilloscope timing was waived for the experimental candidate; do not claim instrumented compliance without it.
