# OpenDMXNode development roadmap

OpenDMXNode is a portable replacement firmware platform for Ethernet-to-DMX controllers. The mapped STM32F107 dual-port controller and its starter firmware are the baseline. Preserve DHCP, static IPv4, boot-held factory reset, web management, staged web updates and the verified board mappings. Extend the existing firmware and management interface. See [PROGRESS.md](PROGRESS.md) for implementation and verification evidence.

PlatformIO is the primary embedded build environment. Keep protocol and routing code independent of MCU headers, use bounded embedded buffers, and size port resources from the board profile. The initial target has 64 KiB RAM and a 118 KiB application partition within its 256 KiB Flash. Preserve the bootloader, staging, and configuration boundaries.

## P0 — Functional lighting node

| Step | Task | Estimated effort |
| --- | --- | --- |
| R0.1 | Audit firmware and update the roadmap | 15–30 min |
| R0.2 | Review hardware abstraction and board profiles | 15–30 min |
| R0.3 | Review DMX transmission implementation | 15–30 min |
| R0.4 | Complete standards-compliant DMX transmission | 30–60 min |
| R0.5 | Add continuous DMX refresh and frame buffering | 30–60 min |
| R0.6 | Support multiple independent physical DMX ports | 30–60 min |
| R0.7 | Implement Art-Net packet handling | 30–60 min |
| R0.8 | Implement Art-Net discovery and port advertisement | 15–30 min |
| R0.9 | Add universe routing and port assignments | 30–60 min |
| R0.10 | Integrate Art-Net with DMX output | 15–30 min |
| R0.11 | Implement sACN (E1.31) packet handling | 30–60 min |
| R0.12 | Integrate sACN multicast and unicast | 30–60 min |
| R0.13 | Integrate sACN with DMX output | 15–30 min |
| R0.14 | Run hardware-in-the-loop output tests | 30–60 min |

**Milestone 1 — Working lighting output node.** Verify Art-Net discovery and physical DMX control from Art-Net and sACN. Run both ports independently on distinct universes, including one port per protocol at the same time. Show that DMX refresh continues independently of network packet timing. Compare channel data through the factory reference node and verify serial timing with an oscilloscope or logic analyser. Recheck network and management behavior, including web updates, and measure Flash and RAM against the target budgets. Use official protocol specifications as the conformance reference. Stop for review.

## P1 — Reliability and source management

| Step | Task | Estimated effort |
| --- | --- | --- |
| R1.1 | Track Art-Net sources and sequence numbers | 30–60 min |
| R1.2 | Implement HTP merging | 15–30 min |
| R1.3 | Implement LTP merging | 30–60 min |
| R1.4 | Track sACN sources and priority | 30–60 min |
| R1.5 | Handle source expiration and stream termination | 15–30 min |
| R1.6 | Add configurable signal-loss behavior | 15–30 min |
| R1.7 | Test Ethernet interruption and recovery | 15–30 min |
| R1.8 | Add watchdog and reset diagnostics | 15–30 min |
| R1.9 | Test sustained operation and resource usage | 30–60 min |

**Milestone 2 — Reliable lighting output node.** Exercise multiple sources, competing priorities, signal loss, and network interruptions. Verify autonomous recovery and sustained operation under load. Stop for review.

## P1 — Bidirectional DMX

| Step | Task | Estimated effort |
| --- | --- | --- |
| R2.1 | Review existing DMX receiver functionality | 15–30 min |
| R2.2 | Implement DMX reception and break detection | 30–60 min |
| R2.3 | Add safe per-port direction management | 15–30 min |
| R2.4 | Implement DMX-to-Art-Net | 15–30 min |
| R2.5 | Implement DMX-to-sACN | 30–60 min |
| R2.6 | Run bidirectional hardware-in-the-loop tests | 30–60 min |

**Milestone 3 — Bidirectional lighting node.** Verify that each physical port can be configured independently for DMX input or output using either lighting protocol. Stop for review.

## P1 — Web management expansion

| Step | Task | Estimated effort |
| --- | --- | --- |
| R3.1 | Review existing configuration and persistence | 15–30 min |
| R3.2 | Add a validated per-port configuration model | 30–60 min |
| R3.3 | Add the DMX port configuration API | 15–30 min |
| R3.4 | Add the DMX port configuration web page | 30–60 min |
| R3.5 | Extend device overview and status | 15–30 min |
| R3.6 | Add diagnostic counters and API | 30–60 min |
| R3.7 | Add a diagnostics web page | 15–30 min |
| R3.8 | Review firmware update integrity, compatibility and recovery | 30–60 min |
| R3.9 | Add factory reset and persistence regression tests | 15–30 min |

Per-port configuration should cover enabled state, direction, protocol, universe, refresh rate, channel count, merge policy, signal-loss behavior, and input destinations. Preserve network configuration, factory reset, and web firmware updates. Let each physical switch have a user-selected action, defaulting to no action. Support temporary input and output overrides once safe bidirectional operation is implemented; releasing a switch restores the configured direction. Also consider blackout, test pattern, scene, identification, and locking web changes. Do not present unfinished actions as operational.

Network configuration must offer DHCP (the default), automatic 2.x.x.x, automatic 10.x.x.x, and custom IPv4. Investigate how the existing firmware derives its automatic addresses, masks and gateways before implementing compatible behavior; validate persistence, migration, factory reset and operation for each mode.

For DMX input, use a user-configured Art-Net unicast destination; provide sACN multicast by default and an optional unicast destination. Add optional password protection for web management, disabled until the user sets a password. Define which operations are protected, password storage and recovery, and the transport limitations; enforce protection server-side and test it before considering the feature complete.

**Milestone 4 — Fully configurable factory firmware replacement.** Verify installation, configuration, updates, and operation through the documented workflow, with no routine SWD access after initial installation. Complete the firmware update readiness review and recovery tests before treating the update path as production-ready. Stop for review.

## P1 — Portability and release preparation

| Step | Task | Estimated effort |
| --- | --- | --- |
| R4.1 | Add a native Linux build and simulated DMX ports | 30–60 min |
| R4.2 | Add automated protocol regression tests | Multiple sessions |
| R4.3 | Validate one-port and four-port board profiles | 30–60 min |
| R4.4 | Review hardware abstraction portability | 30–60 min |
| R4.5 | Review embedded memory and performance | 30–60 min |
| R4.6 | Document installation and recovery | 15–30 min |
| R4.7 | Document hardware porting and contributing | 30–60 min |
| R4.8 | Review licensing and dependencies | 15–30 min |
| R4.9 | Prepare the initial release candidate | 30–60 min |

Add native packet and routing tests during protocol development wherever practical. Reuse production protocol code in the simulator.

**Milestone 5 — OpenDMXNode v1.0.** Deliver a stable, documented replacement with Art-Net, sACN, bidirectional DMX, web management and updates, and multiple validated board profiles.

## Advanced backlog

**P2 — Advanced functionality.** Live DMX channel monitor, built-in DMX test generator, manual channel override, startup lighting scenes, configurable fallback scenes, configuration import/export, ArtSync, ArtAddress, sACN universe discovery, sACN synchronization, remote syslog, mDNS, Art-Net-to-sACN bridging, sACN-to-Art-Net bridging, advanced source diagnostics, and additional hardware profiles.

**P3 — Long-term expansion.** RDM, RDMnet, bulk node management, additional MCU families and Ethernet PHYs, external Ethernet controllers such as W5500, IPv6, DDP, KiNet, OSC, and pixel outputs.

## Development checkpoints

1. Review the repository and progress record. Skip a step when its acceptance criteria already have evidence.
2. Recommend the next incomplete, unblocked step. Explain its priority and record its estimated effort, measurable acceptance criteria, and required hardware interaction. Wait for approval.
3. Implement only the approved step. Preserve the starter baseline, run relevant tests, and record build and memory usage and the observed results in PROGRESS.md.
4. Recommend the next step and stop. If scope grows during implementation, stop at a safe checkpoint and propose a subdivision. Obtain explicit authorization before flashing hardware.
5. Review the unresolved-items register in PROGRESS.md at every checkpoint. Record newly discovered gaps, update items resolved by later steps with evidence, and remind the user at the end of the roadmap to request a review of anything still open.
