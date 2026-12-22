# OpenDMXNode work list

The completed items record what has been done. Open items describe the remaining work; future investigations are not prerequisites for the existing two-port alpha.

## Completed

- [x] Review restart requirements and apply supported settings live; document remaining DHCP restart behavior in [RESTARTS.md](docs/RESTARTS.md).
- [x] Capture and save scenes without a restart. Input and output capture, persistence and active loss-scene updates were checked on earlier builds; the overnight run also included several saves on the newer build.
- [x] Document the management API, including password authentication, in [API.md](docs/API.md).
- [x] Assess the English-only language selector and remove it until translations exist.
- [x] Apply password changes live; target checks covered password setup, replacement, persistence, rejection and removal.
- [x] Characterize the observed startup forwarding failures: one restart showed all 61 during network unavailability. The precise UDP failure is not known.
- [x] Verify both switches identify themselves in the web interface when configured for that action.
- [x] Verify port 2 sACN input with a stock DMX source: 421 full-frame matches over 12 seconds. The reversed Art-Net mixed-direction paths also passed a 15-second test.
- [x] Run and review an overnight mixed-direction Art-Net soak: 9 h 21 min, with no unexpected mismatches or resets. Two UART errors remain unexplained; see [PROGRESS.md](PROGRESS.md).
- [x] Establish model profiles, board-specific documentation and release packaging; releases provide a model ZIP and a separate `.odn` update. The GPL-3.0-or-later project license is selected.
- [x] Decide to retain the provisional Art-Net OEM code for now and revisit it if an issue arises. Automatic addresses may change if the code changes later.
- [x] Set documentation publishing to releases and perform a requested Pages deployment.

## Open: current board

- [ ] **Validate the identification light visually.** The installed firmware toggles the mapped GPIO and reports state correctly; confirm the physical STA indicator and Overview control on the target.
- [ ] **Validate the updated web interface.** Chrome use of the installed gzip interface was reported successful, and the gzip refusal response returned 406 on target. Check the remaining mobile/browser behavior, password and lock feedback, merge selection, saved-state warnings, maintenance guidance and static-address reconnects. Check fragmented/concurrent requests and other browsers as needed.
- [ ] **Investigate input UART errors and measure memory under load.** Two UART errors appeared early in the overnight run and did not recur. The developer telemetry build adds error-cause and buffer observations; validate it and exercise realistic network and management workloads. Heap and stack high-water observations do not establish worst-case limits.
- [ ] **Check current scene and configuration persistence.** Verify captured values after reload and restart, scene recall and switch/loss overrides with the flash-backed scene and incremental-write build. Several saves occurred during the soak, but their individual results and persistence were not recorded.
- [ ] **Check remaining switch actions and transition failures.** Identify passed for both switches. Exercise blackout, scene, test and lock under traffic, and confirm failed direction/protocol transitions recover or provide clear guidance instead of remaining in `applying` indefinitely.
- [ ] **Exercise network startup and recovery.** Validate DHCP, automatic 10/8, multicast across address changes, reconnects, repeated cold starts and the DHCP restart fallback. Custom static and automatic 2/8 changes passed earlier checks.
- [ ] **Validate update and configuration recovery on target.** Exercise interrupted writes and updates, failed reset, recovery instructions, saved records and pause duration; document rollback limits. Host interruption tests pass but cannot prove real power-loss behavior.
- [ ] **Finish distribution verification.** Exercise the documented release build and relinking route from a fresh toolchain; review component notices, exact toolchain runtime notices, and how source/relinking materials accompany the separately downloaded `.odn`. See [THIRD-PARTY.md](docs/THIRD-PARTY.md).
- [ ] **Expand interoperability checks.** Legacy ArtDmx broadcast and directed ArtPoll/broadcast reply copies passed short local packet tests; restart persistence also passed; validate with additional legacy controllers and network configurations. Exercise additional controllers and source-merging cases and review applicable sACN behavior. Oscilloscope timing was waived for the experimental candidate; do not claim instrumented compliance without it.
- [ ] **Confirm board documentation against additional hardware.** The photographs and J101 wiring describe the pictured board. Verify other revisions independently and repeat the factory-install/recovery procedure before treating it as broadly validated.

## Future work

- [ ] **Evaluate the four-port board after it arrives.** Identify the MCU, memory, pinout and compatibility before deciding whether resource optimization is necessary; see [four-port notes](docs/models/four-port/index.md).
- [ ] **Consider additional resource optimizations only if needed.** [Optimization notes](docs/OPTIMIZATION.md) include optional TX, merge, network and RX buffer designs; the separate DMX driver flash prototype needs hardware validation before use.
- [ ] **Add translations if desired.** Choose language-specific firmware builds or runtime locale selection and add appropriate coverage.
- [ ] **Consider broader portability and stable-release work.** Additional boards, simulator, long-duration workloads, synchronization/discovery support and further interoperability are future scope.
