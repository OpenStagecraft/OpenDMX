# Restart and live-apply review

Management action assessment:

| Action | Current behavior | Assessment |
| --- | --- | --- |
| Capture or manually save a scene | Pause DMX for Flash and apply live; no restart | Implemented and device-tested, including active loss-scene updates and persistence across reboot. A failed write leaves the old scene intact. |
| Save lighting port settings | Pause DMX for Flash and apply live | Routing and direction changes stop the previous mode, complete sACN termination and retry until the new mode starts. The API reports per-port application status. |
| Save name or IP settings | Name and static-address changes apply live; transitions to or from DHCP restart | Static IP changes are delayed until the response is sent and require reconnecting. DHCP transitions remain restart-based pending a safe DHCP test environment and recovery validation. |
| Set or remove management password | Pause DMX for Flash and apply live; no restart | Implemented and device-tested for setup, change, rejection, persistence and removal. The browser updates its tab credential; visual browser verification remains. |
| Firmware update | Pause DMX for upload, stage, restart | Restart required to install the new application with the existing bootloader. |
| Restart button | Restart | Explicitly requested by the user. |
| Unlock or lock browser tab | No restart | Browser session action only. |

Flash operations stall the MCU and currently abort and pause active DMX output and input, so removing a reboot does not mean the lighting signal will be uninterrupted. Verify each change on hardware and preserve the ability to recover after an interrupted write.
