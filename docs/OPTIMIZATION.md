# Firmware and configuration optimization

These measurements describe the current ArtNet-DMX2 development build, not every model or a guarantee about the future four-port controller. No target was accessed during the measurements. The firmware currently reports alpha.2 but includes unreleased local changes; it is not the published alpha.2 image.

The gzip web asset candidate built to 92,156 bytes of application flash, saving 19,300 bytes from the immediately preceding 111,456-byte build. With the subsequent incremental configuration-write change, the current image with the UART direction fix and identification light is 92,976 bytes, leaving 27,856 bytes in the application slot. Static RAM remains 56,092 bytes. The change is local and requires browser, HTTP fragmentation, concurrent-request and device testing.

## Current resource use

Before the flash-backed scene change, the measured application image occupied 111,456 of 120,832 bytes of application flash, leaving 9,376 bytes. Static RAM was 57,112 of 65,536 bytes. After the 1,536-byte C heap limit and the 6,144-byte linker-enforced stack reserve, only 744 bytes remained outside those budgets. The stack reserve is not a measured worst-case bound. The current configuration record is 1,180 bytes. Before incremental writes, the measured `save_all` function reserved 1,188 bytes plus saved registers, excluding callers and interrupts.

| Allocation in the current two-port build | Bytes | Scaling |
| --- | ---: | --- |
| lwIP packet pool | 12,259 | Network pool, shared |
| Ethernet DMA buffers and descriptors | 9,312 | Network interface, shared |
| lwIP heap | 8,211 | Network heap, shared |
| DMX receive driver state | 5,264 | Two ports |
| Art-Net source state | 4,152 | Two ports |
| sACN source state | 2,160 | Two ports, plus a 1,080-byte shared scratch copy |
| Lighting output state | 2,184 | Two ports |
| Input forwarders and retained input levels | 2,536 | Two ports |
| Saved scene levels | 1,026 | Two ports |
| DMX transmit driver state | 1,136 | Two ports |

Values are linker symbol sizes and include structure padding or pool metadata; they must not be added to static RAM again. Duplicating only the listed per-port allocations for two additional equivalent ports would add about 18,458 bytes, excluding other per-port state. This exceeds the current MCU's RAM even before runtime heap and stack. A four-port implementation must use measured resources and the actual board's capabilities, not assume this MCU or these buffer counts.

## Avoid unnecessary writes

The local candidate skips a configuration page erase and both program calls when the complete requested record is identical to an already valid, current-schema record. Older schemas still migrate, a corrupt active record is rejected to avoid copying damaged scenes, and factory reset forces a new committed record before erasing the previous page. Native checks cover unchanged configuration, ports, scenes and password state, migration, corruption and reset with stale settings. Relative to the immediately preceding local build, this costs 96 bytes of application flash and no additional static RAM. Web POSTs still pause DMX before the comparison, so this reduces flash wear and actual writes, not necessarily the whole pause. Device testing is still required.

## Incremental configuration writes

The local candidate writes the schema-4 prefix, scenes and security data incrementally into the inactive page, calculates the checksum from the written data and commits last. The active record is validated before copying, the new record is validated before it becomes active, and a stale scene pointer into the page being erased is rejected. The record format and two-page allocation are unchanged. Flash-write checks verify each programmed halfword. Host interruption checks cover every write phase, including blackout defaults and factory reset; hardware interruption and timing validation remain open.

The ARM build reserves 188 bytes in `save_all`, plus saved registers, callers and interrupts, compared with 1,188 bytes before this change. This saves 1,000 bytes of that function's temporary stack allocation, not static RAM or a measured worst-case stack peak. The incremental implementation adds 280 bytes to the preceding 92,156-byte application build. Configuration saves already quiesce lighting; additional duration must be measured on the target.

## Read saved scenes from flash

The current local candidate no longer keeps both saved scenes in persistent RAM. A valid committed schema-3 or schema-4 record supplies its scene levels from flash when needed; missing scenes and defaults are blackout. A single existing 513-byte transient buffer is shared between scene and test-pattern rendering, then copied into the output refresh buffer. The shared buffer assumes serialized lighting calls and that output updates copy synchronously; DMA continues to use its own RAM buffer. The configuration save writes the next record incrementally to the inactive page, and a failed factory reset still presents defaults until reboot or a successful save.

The application now uses 56,092 bytes of static RAM, down from 57,112: **1,020 bytes saved** for the current two-port build. Before the later gzip and incremental-write changes, its image was 111,456 bytes, unchanged from the pre-scene-change candidate. The configured C heap and stack reserves remain unchanged; 1,764 bytes remain outside those budgets. Native checks cover schema-3 migration, both scene endpoints, blackout defaults, interrupted saves and failed reset, and the lighting tests cover scene/test switches and loss-scene behavior. Existing native network and web checks pass. This candidate has not been installed or timed on hardware.

On the current STM32F10 flash, reads stall while a flash program or erase is in progress ([ST PM0075](https://www.st.com/resource/en/programming_manual/cd00283419-stm32f10xxx-flash-memory-microcontrollers-stmicroelectronics.pdf)). Existing management writes already quiesce DMX; the active configuration page remains intact while data is copied to the inactive page, and every flash write verifies the programmed halfwords. Different device profiles may have different flash timing and read-while-write behavior. The active record is validated when loaded and before saving, but not revalidated on every scene read, so flash corruption after startup could affect a recalled scene before the next validation. A configuration save is rejected if the active record has become corrupt, preventing damaged scene bytes from being committed again. Scene override traffic, saves, interrupts, simultaneous web requests and recovery must be measured on target before release.

## Move zero-filled driver state out of the image

In the earlier 57,112-byte-RAM build, the RX and TX drivers mixed nonzero hardware constants and large mutable frame/queue arrays in initialized static structures. Their zero-filled arrays therefore occupy both initialized RAM and image flash. An isolated prototype moved hardware settings into small read-only tables and placed mutable driver state in zero-initialized storage. The prototype application image decreased from 111,456 to 105,232 bytes: **6,224 bytes saved**. Static RAM stayed at 57,112 bytes. The prototype built and passed the existing host checks, but those checks do not exercise the STM32 register-level initialization or interrupt ordering. It is not part of the working firmware and requires targeted driver tests and device-to-device validation before use. The local exploratory patch is kept in the ignored `investigation/optimizations/` directory.

## Web assets

The built HTML and CryptoJS response arrays measure 24,096 and 7,302 bytes. Compressing those complete arrays offline with gzip produced 7,995 and 2,776 bytes, respectively: an approximate combined reduction of 20,627 bytes before implementation overhead. These estimates include the existing response headers and terminators. The local candidate sends compressed bodies with appropriate headers and gzip negotiation; the measured net firmware saving is 19,300 bytes. See [the compression comparison](FLASH-OPTIMIZATION.md).

## Configuration storage geometry

For the current 256 KiB flash layout, the bootloader occupies `0x08000000–0x08001fff`, the application `0x08002000–0x0801f7ff`, the staging image `0x08020000–0x0803d7ff`, and its record `0x0803d800–0x0803dfff`. Two unused 2 KiB pages lie at `0x0803e000–0x0803efff`, before the current two single-page configuration copies at `0x0803f000–0x0803ffff`. There is also a separate 2 KiB gap between application and staging. These are properties of the current code's map, not an allocation for another board.

A four-port record with the same layout would occupy 2,248 bytes, so each redundant bank would need at least two 2 KiB pages. On a compatible 256 KiB layout with the same erase geometry, the four pages at `0x0803e000–0x0803ffff` could be investigated as two 4 KiB banks without overlapping the current staging record. This is a design possibility, not a supported layout: it overlaps both existing configuration pages, so preserving existing records, reset semantics, bootloader updates, interrupted writes and migration requires an explicit transactional design. The four-port hardware's actual MCU, capacity and erase geometry are not yet known.

Alternative layouts include independently committed settings and scenes, or sparse scene encoding with a raw fallback. Compression cannot guarantee that arbitrary DMX levels fit in one page: four uncompressed scenes alone are 2,048 bytes before settings, metadata or integrity checks. Multiple independent records also need a defined way to preserve cross-record consistency and to recover from interrupted updates. Compare erase endurance, DMX pauses, stack use and worst-case size before choosing a format.

## Future RAM candidates

Art-Net and sACN both retain source tables per port even though each port selects one protocol at a time. A shared or union-backed per-port allocation could potentially save up to about 1,080 bytes per port, the size of the smaller sACN table, but only after proving safe lifetimes across protocol changes, asynchronous cleanup and failed transitions. LTP ownership currently uses one byte per channel even though there are two sources and an invalid state; packing three states into two bits could reduce the persistent owner table by 384 bytes per port. Both ideas affect active lighting paths, add complexity or CPU work, and need source-merging, transition, timing and target tests. Neither is implemented.

## Per-port network-to-DMX review

These are optional notes for evaluating the four-port controller once its hardware and resource needs are known. They are not a commitment to make these changes.

The local ArtNet-DMX2 ARM ELF reserves 56,092 bytes of static SRAM. Object symbols attribute these two-port totals to the listed subsystems; sizes include object metadata and alignment, not just channel arrays. The same allocations remain reserved regardless of direction or selected protocol.

| Per-port subsystem | Two-port symbol | Approximate bytes per port |
| --- | ---: | ---: |
| DMX receive driver and event queue | 5,264 | 2,632 |
| Art-Net merge sources and LTP state | 4,152 | 2,076 |
| sACN merge sources | 2,160 | 1,080 |
| Lighting output, source and refresh state | 2,184 | 1,092 |
| DMX transmit driver | 1,136 | 568 |
| Input forwarding state and saved input levels | 2,536 | 1,268 |
| Total | 17,432 | 8,716 |

Shared static scratch includes 1,025 bytes for Art-Net expiration, 1,080 bytes of sACN transactional scratch, 513 bytes of sACN rendered output and 513 bytes of lighting transient output. Packet receive also uses stack: the current ARM Art-Net receive and routing functions reserve 552 and 1,124 bytes respectively, plus saved registers and callers. These are not per-port static buffers.

The output path retains a 513-byte last network source frame, a 513-byte refresh frame (including overrides), and a 513-byte event-transmit DMA frame. The copies preserve source snapshots, switch/loss override recovery and a stable in-flight frame. Pointing DMA at an updateable frame could remove one 513-byte array per output, but produces mixed frames and requires a new lifetime and interrupt contract. Updating only outside the DMA window may preserve coherent output, but must handle packet bursts and all override, start-code and pause transitions without blocking the network loop. Configurable slot counts rule out assuming every frame contains 513 bytes. RDM is not implemented; future support needs nonzero start codes and explicit bidirectional turnaround.

Art-Net and sACN listeners copy up to 530 and 638 bytes respectively from a possibly chained pbuf into stack arrays. Their parser data fields point into those arrays and are valid only during the callback. A contiguous-pbuf fast path plus chained fallback could reduce stack use and copies, but cannot bypass source tracking and merging by blindly writing the output frame. Ethernet DMA still copies to an lwIP pbuf first.

Art-Net stores two 512-byte source arrays plus 512-byte LTP values and 512-byte LTP owners per port; sACN separately stores two 513-byte source arrays and metadata, using equal-highest-priority HTP. A single temporary buffer cannot retain two live sources across packets and expiry. Candidate savings include a tagged union for mutually exclusive Art-Net and sACN source state (up to 1,080 bytes per port before integration overhead), packing LTP owners into two bits per channel (384 bytes per port), and direction-aware storage that reuses TX and RX driver space (at most 568 bytes per port before integration overhead). These are separate upper estimates; they must not be assumed additive without implementation. On-demand merge buffers need a bounded pool and an explicit allocation-failure policy; the configured C heap is only 1,536 bytes.

The RX queue alone uses 2,048 bytes per port for 1,024 16-bit entries. It is an RX event ring, not a TX FIFO. Reducing it or the shared Ethernet and lwIP pools needs occupancy measurements and burst/slow-service testing. A four-port application is currently rejected by board and web guards, and hardware resources, per-port configuration, persistence, synchronization, discovery and interrupt mapping still need work. No optimization above establishes that four ports fit within 64 KiB with adequate stack, heap and operational margin.

Each input forwarder currently owns a 638-byte encoded-packet array, although sending copies the packet into an lwIP pbuf before returning. A single shared encoding scratch area could theoretically save 1,914 bytes across four forwarders if main-context serialization and callback non-reentrancy are enforced, including asynchronous sACN termination; this is not yet implemented or proven. The build's current refresh minimum is 25 ms (40 Hz), and slots are configurable from 1 to 512. No assumptions about synchronized visual output or RDM behavior follow from the current two-port soak.

## Measurement follow-up after the overnight soak

The 9 h 21 min Art-Net run recorded no packet drops or queue overflows, but did not capture packet-pool or RX-queue occupancy. lwIP's current build already enables `MEMP_STATS` and allocates per-pool statistics, including a maximum-used count and allocation errors for the pbuf pool. Exposing those existing values in diagnostics and the soak report is a candidate measurement change; it would not add a new packet pool, but code, response size and any other memory cost must be measured. A high-water count for the DMX ISR event queue and Ethernet descriptor usage would need separate instrumentation. Compare idle, typical, burst, multi-client, scene-save and update workloads before changing buffer sizes.

The run's two new input UART errors occurred between the 60- and 120-second reports; subsequent samples did not increase. The decoder reports overrun or noise as one error event, and may also report a deferred framing condition when a later byte distinguishes it from a break. The counter does not retain a cause, timestamp or raw flags. Scene saves were performed during the run, but their times were not logged, so no correlation is established. Potential future diagnostics should distinguish raw noise, overrun and unresolved framing while preserving correct BREAK handling and avoiding expensive interrupt work; verify counters under injected events and measure their cost before deployment.
