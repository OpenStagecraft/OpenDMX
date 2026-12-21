import gzip
import subprocess
import sys
from pathlib import Path

Import("env")

sys.path.insert(0, str(Path(env.subst("$PROJECT_DIR")) / "scripts"))
from model import get_profile

dependency = get_profile(env.GetProjectOption("custom_odn_model"))["lwip_dependency"]
source = Path(env.subst("$PROJECT_LIBDEPS_DIR/$PIOENV")) / dependency / "src"
env.BuildSources(
    "$BUILD_DIR/lwip",
    str(source),
    ["+<core/*.c>", "+<core/ipv4/*.c>", "+<netif/ethernet.c>",
     "+<apps/http/fs.c>"],
)
env.Append(CPPPATH=[str(Path(env.subst("$PROJECT_DIR")) / "include"),
                    str(Path(env.subst("$PROJECT_DIR")) / "third_party/mbedtls/include")])
env.BuildSources("$BUILD_DIR/mbedtls", "$PROJECT_DIR/third_party/mbedtls/library",
                 ["+<sha256.c>", "+<platform_util.c>", "+<constant_time.c>"])

if env.GetProjectOption("custom_odn_web", "no").lower() == "yes":
    directory = Path(env.subst("$BUILD_DIR")) / "web"
    directory.mkdir(parents=True, exist_ok=True)
    # lwIP does not expose GET request headers through its static-file API.
    # Make a checked, build-local copy with a narrow request-routing hook.
    httpd_source = (source / "apps/http/httpd.c").read_text(encoding="utf-8")
    old = "            return http_find_file(hs, uri, is_09);"
    new = ("            return http_find_file(hs, odn_http_encoding_uri(uri, crlf + 2, "
           "data_len - (size_t)((crlf + 2) - data)), is_09);")
    if httpd_source.count(old) != 1:
        raise RuntimeError("Unexpected lwIP HTTP request parser; update gzip routing hook")
    httpd_source = '#include "http_encoding.h"\n' + httpd_source.replace(old, new)
    httpd_copy = directory / "httpd.c"
    if not httpd_copy.exists() or httpd_copy.read_text() != httpd_source:
        httpd_copy.write_text(httpd_source)
    env.Append(CPPPATH=[str(Path(env.subst("$PROJECT_DIR")) / "src/starter"),
                        str(source / "apps/http")])
    env.BuildSources("$BUILD_DIR/lwip_httpd", str(directory), ["+<httpd.c>"])
    project = Path(env.subst("$PROJECT_DIR"))
    html = (project / "webui/index.html").read_text(encoding="ascii")
    # Minify only the inline JavaScript; retain the readable source and all
    # HTML/CSS text. Terser and its transitive dependencies are pinned by npm.
    start, end = "<script>", "</script>"
    if html.count(start) != 1 or html.count(end) != 2:
        raise ValueError("Expected one inline script and one external script in webui/index.html")
    before, script_and_after = html.split(start, 1)
    script, after = script_and_after.split(end, 1)
    terser = project / "node_modules/terser/bin/terser"
    if not terser.is_file():
        raise RuntimeError("Web build requires the pinned minifier: run npm ci")
    minified = subprocess.run(["node", str(terser), "--compress", "--mangle"],
                              input=script, text=True, capture_output=True, check=True).stdout
    html = before + start + minified + end + after
    def c_bytes(data):
        return "\n".join("    " + ", ".join(f"0x{byte:02x}" for byte in data[i:i+16]) + ","
                         for i in range(0, len(data), 16))

    def response(body, content_type):
        compressed = gzip.compress(body, compresslevel=9, mtime=0)
        header = ("HTTP/1.0 200 OK\r\n" + f"Content-Type: {content_type}\r\n" +
                  "Content-Encoding: gzip\r\nVary: Accept-Encoding\r\n" +
                  f"Content-Length: {len(compressed)}\r\nConnection: close\r\n\r\n")
        return header.encode("ascii") + compressed

    page = response(html.encode("ascii"), "text/html; charset=utf-8")
    # The checked-in CryptoJS modules are the source of truth. Minify in the
    # original dependency order; stdout adds one newline beyond Terser's file output.
    crypto_dir = project / "third_party/crypto-js"
    modules = ("core.js", "sha256.js", "hmac.js", "pbkdf2.js")
    crypto = subprocess.run(["node", str(terser), *(str(crypto_dir / name) for name in modules),
                             "--compress", "--mangle"], capture_output=True, check=True).stdout
    crypto = crypto.removesuffix(b"\n")
    crypto_response = response(crypto, "application/javascript")
    error_body = b"This interface requires a client that supports gzip.\n"
    error_response = (b"HTTP/1.0 406 Not Acceptable\r\nContent-Type: text/plain; charset=utf-8\r\n"
                      b"Vary: Accept-Encoding\r\nConnection: close\r\nContent-Length: " +
                      str(len(error_body)).encode("ascii") + b"\r\n\r\n" + error_body)
    generated = directory / "starter_fsdata.h"
    paths = ("index", "ports", "scenes", "network", "diagnostics", "security", "maintenance")
    entries = []
    for i, path in enumerate(paths):
        previous = "NULL" if i == 0 else f"&file_{i-1}"
        entries.append(f'''static const unsigned char path_{i}[] = "/{path}.html";
static const struct fsdata_file file_{i} = {{
    .next = {previous}, .name = path_{i}, .data = page, .len = sizeof(page),
    .flags = FS_FILE_FLAGS_HEADER_INCLUDED,
}};''')
    contents = f"""static const unsigned char page[] = {{
{c_bytes(page)}
}};
{chr(10).join(entries)}
static const unsigned char crypto_path[] = "/crypto.js";
static const unsigned char crypto_page[] = {{
{c_bytes(crypto_response)}
}};
static const struct fsdata_file crypto_file = {{
    .next = &file_{len(paths)-1}, .name = crypto_path, .data = crypto_page,
    .len = sizeof(crypto_page), .flags = FS_FILE_FLAGS_HEADER_INCLUDED,
}};
static const unsigned char error_path[] = "/odn-encoding-unsupported";
static const unsigned char error_page[] = {{
{c_bytes(error_response)}
}};
static const struct fsdata_file error_file = {{
    .next = &crypto_file, .name = error_path, .data = error_page,
    .len = sizeof(error_page), .flags = FS_FILE_FLAGS_HEADER_INCLUDED,
}};
#define FS_ROOT (&error_file)
#define FS_NUMFILES {len(paths)+2}
"""
    if not generated.exists() or generated.read_text() != contents:
        generated.write_text(contents)
    env.Append(CPPPATH=[str(directory)])
    # lwIP names the included file through HTTPD_FSDATA_FILE, so the
    # automatic include scanner cannot discover this dependency.
    env.Depends("$BUILD_DIR/lwip/apps/http/fs.o", str(generated))
