# Configuring a node

Connect to the node's IP address in a modern browser that supports gzip-encoded HTTP responses. The configuration interface is sent compressed; the JSON and binary API responses remain uncompressed. On first startup, check the DHCP server for `OpenDMXNode`. The Overview, Lighting ports, Scenes, Network, Security, Diagnostics and Maintenance pages are available from the navigation menu. On Overview, turn on the identification light to locate the node; turn it off again when finished. It also turns off when the node restarts.

## Network

On **Network**, set the device name, optionally enable legacy Art-Net discovery, and choose DHCP, automatic 2.x.x.x, automatic 10.x.x.x, or a custom address, subnet mask and optional gateway. DHCP is the default. Legacy discovery sends periodic directed-broadcast ArtPoll requests and broadcast copies of ArtPollReply alongside unicast replies. Broadcast replies are not Art-Net 4 compliant; responses are not used to build an automatic subscription list. Automatic addresses use the device MAC and a provisional Art-Net OEM code; they can change if that code changes. Changing between static modes applies live and the browser attempts to reconnect to the new address. Switching to or from DHCP restarts the node; find its new lease or saved address if the page cannot reconnect. Automatic 10/8 and address-change recovery need further validation.

## Lighting ports

On **Lighting ports**, select a protocol and direction for each port, or select Disabled. Match the universe to the controller. For an input, set the forwarding destination: Art-Net offers unicast and an opt-in legacy subnet broadcast; for sACN, `0.0.0.0` selects multicast and an address selects unicast. Legacy ArtDmx broadcast is not Art-Net 4 compliant and can create feedback loops; use it only where needed. For an output, choose the channel count, refresh interval, Art-Net merge mode and loss behavior. Settings save together and apply live; DMX pauses briefly during the flash write and a direction change may take a moment.

Choose a physical switch action for each port, or leave the default **No action**. Direction overrides apply only while the switch is active. Do not connect outputs together, including when using a direction override. Physical switch operation has not yet been fully tested.

## Scenes and signal loss

On **Scenes**, use **Save current port 1 levels** or **Save current port 2 levels** to store the most recent DMX input or network-source frame. A valid frame must have arrived since startup or the last direction change. Capture uses the last valid frame even after a signal stops; output switch and loss overrides do not change what is captured. Use **Advanced: edit channel values** to enter levels manually; omitted channels become zero. Saving applies the scene live, with a brief DMX pause.

Select **Hold last**, **Blackout**, or **Recall saved scene** and a timeout on Lighting ports. The timer begins after the first frame. Saved scenes default to blackout and live levels return when the signal resumes, unless a switch action is active.

## Security

On **Security**, optionally set a password. Password protection is off by default. After enabling it, unlock each browser tab to make changes; the password can be changed or removed there. Changes apply live. A factory reset removes the password.

**HTTP is unencrypted.** The browser sends a reusable password-derived credential that someone observing the network can capture and reuse. Read-only status and settings remain accessible without a password. Use a trusted management network and a unique password. Physical SWD access, older firmware and configuration-record fallback can bypass or restore earlier security settings. The switch-based web lock is not a substitute for authentication.

## Diagnostics and maintenance

**Diagnostics** shows link status, watchdog/reset information, network counters and sampled memory metrics. The PHY symbol counter wraps and is not a packet-loss counter. Sampled stack gap excludes C heap use and can miss peaks. **Maintenance** uploads `.odn` updates and restarts the node; see [Installation](installation.md) for updates and factory reset. Saving and uploading can briefly pause DMX.

Integrators can refer to the project's `docs/API.md` for endpoints and password-enabled requests.
