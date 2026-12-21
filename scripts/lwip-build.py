import json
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
     "+<apps/http/httpd.c>", "+<apps/http/fs.c>"],
)
env.Append(CPPPATH=[str(Path(env.subst("$PROJECT_DIR")) / "include"),
                    str(Path(env.subst("$PROJECT_DIR")) / "third_party/mbedtls/include")])
env.BuildSources("$BUILD_DIR/mbedtls", "$PROJECT_DIR/third_party/mbedtls/library",
                 ["+<sha256.c>", "+<platform_util.c>", "+<constant_time.c>"])

if env.GetProjectOption("custom_odn_web", "no").lower() == "yes":
    directory = Path(env.subst("$BUILD_DIR")) / "web"
    directory.mkdir(parents=True, exist_ok=True)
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
    response = (
        "HTTP/1.0 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n"
        f"Content-Length: {len(html)}\r\nConnection: close\r\n\r\n{html}"
    )
    quoted = "\n".join(json.dumps(line) for line in response.splitlines(keepends=True))
    crypto = (Path(env.subst("$PROJECT_DIR")) / "webui/crypto-js.min.js").read_text(encoding="ascii")
    crypto_response = ("HTTP/1.0 200 OK\r\nContent-Type: application/javascript\r\n"
                       f"Content-Length: {len(crypto)}\r\nConnection: close\r\n\r\n{crypto}")
    crypto_quoted = "\n".join(json.dumps(line) for line in crypto_response.splitlines(keepends=True))
    generated = directory / "starter_fsdata.h"
    paths = ("index", "ports", "scenes", "network", "diagnostics", "security", "maintenance")
    entries = []
    for i, path in enumerate(paths):
        previous = "NULL" if i == 0 else f"&file_{i-1}"
        entries.append(f'''static const unsigned char path_{i}[] = "/{path}.html";
static const struct fsdata_file file_{i} = {{
    .next = {previous}, .name = path_{i}, .data = page, .len = sizeof(page) - 1,
    .flags = FS_FILE_FLAGS_HEADER_INCLUDED,
}};''')
    contents = f"""static const unsigned char page[] =
{quoted};
{chr(10).join(entries)}
static const unsigned char crypto_path[] = "/crypto.js";
static const unsigned char crypto_page[] =
{crypto_quoted};
static const struct fsdata_file crypto_file = {{
    .next = &file_{len(paths)-1}, .name = crypto_path, .data = crypto_page,
    .len = sizeof(crypto_page) - 1, .flags = FS_FILE_FLAGS_HEADER_INCLUDED,
}};
#define FS_ROOT (&crypto_file)
#define FS_NUMFILES {len(paths)+1}
"""
    if not generated.exists() or generated.read_text() != contents:
        generated.write_text(contents)
    env.Append(CPPPATH=[str(directory)])
    # lwIP names the included file through HTTPD_FSDATA_FILE, so the
    # automatic include scanner cannot discover this dependency.
    env.Depends("$BUILD_DIR/lwip/apps/http/fs.o", str(generated))
