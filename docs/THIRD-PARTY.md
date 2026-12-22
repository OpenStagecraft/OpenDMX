# Third-party notices

The firmware uses [lwIP 2.2.1](https://savannah.nongnu.org/projects/lwip/) and [libopencm3](https://libopencm3.org/). Their included license texts are [lwIP](LWIP-LICENSE.txt), [libopencm3 LGPL 3.0](LIBOPENCM3-LGPL-3.0.txt), and [GPL 3.0](GPL-3.0.txt). Release ZIPs include these notices and source/build materials; applicability and relinking sufficiency still require review.

The optional management password feature uses Mbed TLS 3.6.8 SHA-256 and utility code under the Apache License 2.0; see [its license](https://github.com/OpenStagecraft/OpenDMX/blob/main/third_party/mbedtls/LICENSE). The browser uses CryptoJS 4.2.0 under the MIT license; see [its license](https://github.com/OpenStagecraft/OpenDMX/blob/main/third_party/crypto-js/LICENSE). The browser bundle is generated and minified at build time from the included readable CryptoJS source files.

The build uses Terser to minify the project's inline JavaScript; Terser and its npm dependencies are build-time tools, pinned in `package-lock.json`, and are not bundled into the device's web page. Include their exact versions and applicable notices when distributing build tools or a self-contained build environment.

## Distribution review (2026-12-19)

This is a technical inventory for review, not a legal opinion. The older local alpha.5 artifact directory lacked the accompanying licenses and build materials. Current release packages include notices, sources, application and bootloader objects, and [relinking guidance](RELINKING.md); standalone update downloads and the completeness of the proposed relinking route still need review.

- **libopencm3:** The bootloader and application statically link the LGPL-3.0-or-later library. On distribution, include the LGPL and GPL texts and the required notices; provide the relevant library source and an appropriate way to relink the application with a modified library, such as the corresponding application source with build/link materials or suitable object files. Preserve permissions to modify the library and reverse-engineer for debugging those modifications. LGPL section 4(e) may also require installation information for a covered User Product. Confirm applicability and whether the exact build/source package satisfies the terms. See [upstream license](https://github.com/libopencm3/libopencm3) and [LGPL text](https://raw.githubusercontent.com/libopencm3/libopencm3/master/COPYING.LGPL3).
- **lwIP and bundled PolarSSL SHA-1:** Their permissive licenses require retaining copyright notices, conditions and disclaimers in source, and reproducing them in documentation or other materials accompanying binaries. Avoid implying the named authors endorse the product. See [lwIP license](https://github.com/lwip-tcpip/lwip/blob/STABLE-2_2_1_RELEASE/COPYING) and the PolarSSL notice below.
- **Mbed TLS:** Its included files are dual-licensed Apache-2.0 OR GPL-2.0-or-later; the current notice chooses Apache-2.0. Include the applicable license, retain required notices, mark modified files, and include applicable NOTICE attributions if the upstream distribution has them. See [Mbed TLS licensing](https://mbed-tls.readthedocs.io/en/latest/kb/licensing/how-is-mbedtls-protected/) and [Apache 2.0 section 4](https://www.apache.org/licenses/LICENSE-2.0).
- **CryptoJS:** The minified browser code is included in the firmware; include its MIT copyright and permission notice with distributed copies. See the [upstream license](https://github.com/brix/crypto-js/blob/4.2.0/LICENSE).
- **Toolchain runtime:** The linked image contains C runtime functions. The installed toolchain includes Newlib 4.1.0 and GCC 10.3.1 license materials. Identify the exact linked Newlib/libgcc members and preserve applicable notices and exceptions; do not assume all of Newlib has a single license. If distributing the toolchain itself, review its additional licenses separately.
- **Art-Net:** Artistic Licence publishes conditions for Art-Net products, including attribution and OEM identification; see [Art-Net conditions](https://art-net.org.uk/) and the [OEM code zone](https://art-net.org.uk/oem-code-zone/). The release package README and main README include the attribution. OpenDMXNode uses the global OEM code and does not plan to request a product-specific code.

OpenDMXNode's own code is licensed under GPL-3.0-or-later. Confirm authorship and observe the third-party terms independently when distributing the firmware. Generate firmware artifacts at release time rather than committing generated artifact directories to GitHub. For each release, determine how to make exact dependency sources, notices, versions, build inputs and relinking instructions available alongside the generated artifacts. This follow-up does not block firmware development. The locally ignored investigation directory is not part of the tracked source and should not be treated as a release source archive.

### Runtime inventory from the alpha.3 rebuild

An isolated alpha.3 rebuild with the packaged source, GCC 10.3.1 and Newlib 4.1.0 produced a linker map containing these Newlib `libc_nano.a` archive members in the application: `atoi`, `ctype_`, `errno`, `impure`, `lock`, `malloc`, `memchr-stub`, `memcmp`, `memcpy-stub`, `memmove`, `memset`, `mlock`, `nano-freer`, `nano-mallocr`, `nano-msizer`, `nano-reallocr`, `nano-svfprintf`, `nano-vfprintf_i`, `reent`, `sbrkr`, `snprintf`, `strchr`, `strcmp`, `strcpy`, `strlen`, `strncmp` and `strtol` (each archive member has the `lib_a-` prefix and `.o` suffix). The map did not identify `libgcc.a` or Newlib archive members in the bootloader, or `libgcc.a` members in the application. This is an inventory of that rebuild, not a guarantee for later releases or a file-by-file license determination.

The ZIP includes Newlib's `COPYING.NEWLIB` and GCC's `COPYING.RUNTIME` under `source-and-build-materials.tar.gz` in `dependencies/toolchain-licenses/`. Compared with the upstream Newlib 4.1.0 release, the packaged `COPYING.NEWLIB` contains an additional RTEMS-related notice. The upstream source provides likely matches for many runtime objects, but it has not been established as the exact patched source for the shipped toolchain. The Newlib notice itself says individual source files can have their own terms; matching the linked members to their exact source-level notices and confirming the accompanying materials remain open.

The UUIDv5 source identity uses lwIP's bundled PolarSSL SHA-1 implementation, which carries this notice:

```
 FIPS-180-1 compliant SHA-1 implementation

 Based on XySSL: Copyright (C) 2006-2008  Christophe Devine

 Copyright (C) 2009  Paul Bakker <polarssl_maintainer at polarssl dot org>

 All rights reserved.

 Redistribution and use in source and binary forms, with or without
 modification, are permitted provided that the following conditions
 are met:
 
   * Redistributions of source code must retain the above copyright
     notice, this list of conditions and the following disclaimer.
   * Redistributions in binary form must reproduce the above copyright
     notice, this list of conditions and the following disclaimer in the
     documentation and/or other materials provided with the distribution.
   * Neither the names of PolarSSL or XySSL nor the names of its contributors
     may be used to endorse or promote products derived from this software
     without specific prior written permission.
 
 THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED
 TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
 LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
 NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```
