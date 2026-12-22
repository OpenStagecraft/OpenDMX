# Features and limitations

## Lighting ports

Each supported port can be disabled or configured independently for DMX input or output using Art-Net or sACN. Set the universe, destination for inputs, and the output channel count and refresh interval. Output defaults are 512 channels and 25 ms. Art-Net output supports HTP or LTP merging. sACN output tracks up to two sources, selects the highest priority, and HTP-merges equal priorities; source selection and interoperability need further validation.

For DMX input, Art-Net forwards to a configured unicast IP or, when explicitly selected for legacy compatibility, the current subnet broadcast. ArtDmx broadcast is not Art-Net 4 compliant and can create feedback loops. Optional legacy discovery broadcasts ArtPoll requests and reply copies without automatic subscriber routing; broadcast replies are not Art-Net 4 compliant. sACN forwards by multicast by default or to a configured unicast IP. Short output frames are zero-padded and long frames are truncated to the configured channel count. Synchronized sACN and universe discovery are incomplete; broader standards and controller interoperability are still being reviewed.

## Signal loss and scenes

An output can hold its last levels, black out, or recall its saved scene after the configured timeout. The timeout starts after the first frame is received; live output returns when data resumes, subject to an active switch action. Each saved scene initially contains zero on every channel. Capture saves the latest input or network-source levels; a manual editor is available under Advanced.

## Physical switches

Each switch can be assigned no action, a temporary input or output direction, blackout, 25% test output, saved-scene recall, identification on the status page, or a web-change lock. Releasing a direction override returns the saved direction. The web lock blocks management POSTs and restart; it does not block lighting protocols or SWD. Physical switch actions and transitions need end-to-end hardware validation. Set directions carefully: do not connect two active DMX outputs together.

## Management

The browser interface provides network configuration, security, diagnostics and staged firmware updates. DHCP is the default; automatic Art-Net 2/8 and 10/8 addresses and custom IPv4 are also available. The automatic calculation currently uses a provisional Art-Net OEM code and can change when a release code is assigned.

Optional password protection is disabled by default. HTTP does not encrypt the reusable credential; use a trusted management network. Read-only settings remain accessible. Firmware updates are not signed. See [Configuration](configuration.md) for details.

## Validation status

Basic port paths and management features have had short device-to-device or API checks. Physical switch behavior, longer soaks, worst-case memory, update recovery, DHCP and interoperability remain open. DMX waveforms and strict timing compliance have not been measured with instruments. See the project's TODO and progress records for current evidence.
