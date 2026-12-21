# Flash usage and web asset compression

The application is allocated 120,832 bytes; the bootloader and other flash regions are separate. The build measured after the heap changes uses 111,372 bytes, leaving 9,460. It has 57,112 bytes of static RAM out of 65,536. It reserves a bounded 1,536-byte C runtime heap and 6,144 bytes for stack, but actual runtime use and worst-case stack are not yet validated on the device. Reducing flash use does not by itself resolve RAM headroom.

The editable web page is stored once even though several navigation URLs serve it. Build-time JavaScript minification and removal of the disabled English-only selector reduced the application from 115,952 to 110,800 bytes, a saving of 5,152 before later heap and diagnostics changes. In that snapshot the generated HTML was 23,664 bytes and the separate CryptoJS asset was 7,203 bytes, excluding their HTTP headers and array terminators. The rest of the image includes application code, lwIP, protocol handling, libraries, strings, constants and initialized RAM data.

The local candidate now builds gzip-compressed HTML and JavaScript and serves them directly. A checked, build-local lwIP HTTP parser hook routes requests that explicitly do not accept gzip to an uncompressed 406 response. Requests without an Accept-Encoding header receive gzip; such clients must be able to decode it. API responses remain unchanged. The candidate still needs browser and concurrency tests on the device.

## Compression comparison

These measurements compress each asset from that snapshot separately using Python's standard-library compressors at their maximum compression settings. Subsequent UI changes alter the exact numbers. They measure the assets only; HTTP headers, firmware changes, alignment, any decoder and runtime buffers are additional. The gzip values are reproducible with `mtime=0`.

| Stored content | HTML | CryptoJS | Total | Asset savings |
| --- | ---: | ---: | ---: | ---: |
| Uncompressed | 23,664 | 7,203 | 30,867 | - |
| gzip | 7,820 | 2,699 | 10,519 | 20,348 |
| zlib/deflate | 7,808 | 2,687 | 10,495 | 20,372 |
| XZ/LZMA | 7,608 | 2,688 | 10,296 | 20,571 |
| bzip2 | 7,805 | 2,823 | 10,628 | 20,239 |

The extra XZ/LZMA saving over gzip is only 223 bytes for these files; it is not a standard browser HTTP content encoding and would require a custom client or device decoder. HTTP deflate saves just 24 bytes over gzip and has less useful interoperability history. These numbers do not measure decoder size, speed or memory.

### Serve compressed files directly

Generate gzip assets during the firmware build and serve them with `Content-Encoding: gzip`, correct compressed `Content-Length` and the original content type. Browsers decompress them, reducing both flash storage and network traffic without allocating a decompression window on the MCU. This is the best candidate for the normal browser interface: the measured asset saving is about 20 KB before server and header overhead. Dynamic API responses would remain separate and uncompressed unless explicitly changed.

The lwIP static-file interface does not expose request headers to `fs_open_custom`. The build therefore makes a checked copy of the HTTP parser with a request-routing hook; this is not a modification to the downloaded dependency. Explicit rejection of gzip returns 406, including empty header values and quality-zero cases. No uncompressed page fallback is stored. A missing `Accept-Encoding` header is not by itself an explicit rejection under [HTTP semantics](https://www.rfc-editor.org/rfc/rfc9110.html#section-12.5.3), though some simple clients may still expect plain text. Test browsers, command-line clients, fragmentation, concurrency, response headers, authentication and low-memory behavior on the actual firmware.

### Decompress on the device

Store compressed assets and inflate them while sending normal uncompressed responses. This supports clients without gzip and still saves some flash, but requires decoder code, per-connection state, bounded output buffers and careful integration with lwIP backpressure and multiple clients. It also increases CPU work and sends more network data. Expanding the entire page into RAM is unsuitable: the HTML alone is 23,664 bytes and the static allocation already leaves only 8,432 bytes before stack and heap.

A standard deflate stream may require a 32 KiB history window. A deliberately smaller compression window can reduce decoder RAM at the cost of storage: measured gzip with a 512-byte window uses 11,909 bytes for the prior 24,203-byte HTML and 3,560 for CryptoJS; the current page is slightly smaller. These are compressed sizes, not a measured firmware decoder or per-connection memory footprint. Standard zlib's documented inflate overhead exceeds the window itself, and other compact decoders have different footprints; measure any candidate implementation rather than assuming it fits. See the [zlib memory notes](https://www.zlib.net/zlib_tech.html). Chunked independent streams or a different embedded compression format could bound memory, but cost more framing, code and testing.

## Languages

The removed selector only displayed disabled English; it had no dictionaries or functional language switching. It occupied 539 bytes of uncompressed HTML/CSS, about 125 bytes when gzip-compressed, before alignment. It was not the main size problem.

For future translations, start with a build-time locale that emits one language per firmware image and measure each result. This bounds on-device storage but requires a language-specific firmware image. A runtime selector is more convenient and could share the interface and load only language dictionaries, but every included dictionary still consumes flash and needs implementation and testing. Its actual cost cannot be known until translation text and loading behavior exist. Keep language as an explicit future design choice rather than carrying a nonfunctional control now.
