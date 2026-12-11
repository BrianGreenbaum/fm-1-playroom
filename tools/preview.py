#!/usr/bin/env python3
"""Serve one Playroom web build from memory on the loopback interface."""

import argparse
import mimetypes
import os
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import unquote, urlsplit

PROJECT_DIR = Path(__file__).resolve().parents[1]
INSTALL_DIR = PROJECT_DIR / "app" / "web" / "install"
INSTALL_LINK = b'<nav aria-label="Firmware"><a href="/install/">Install on FM-1</a></nav>'
UPDATER_FILES = ("fm1ota.js", "fm1pkg.js", "fm1ports.js")


def load_assets(build):
    for name in ("emu/index.html", "emu/app.wasm", "emu/worklet.js"):
        if not (build / name).is_file():
            raise FileNotFoundError(f"Missing {build / name}. Run ./build.sh --web first.")

    assets = {}
    for folder in ("emu", "fonts", "words"):
        for path in (build / folder).rglob("*"):
            if path.is_file() and path.relative_to(build).parts[:2] not in (("emu", "o2"), ("emu", "web")):
                name = "/" + path.relative_to(build).as_posix()
                content_type = mimetypes.guess_type(path.name)[0] or "application/octet-stream"
                if path.suffix == ".wasm":
                    content_type = "application/wasm"
                assets[name] = (content_type, path.read_bytes())
    media_type, page = assets["/emu/index.html"]
    page = page.replace(b"</header>", INSTALL_LINK + b"</header>", 1)
    assets["/emu/"] = assets["/emu/index.html"] = (media_type, page)

    assets["/install/"] = ("text/html; charset=utf-8", (INSTALL_DIR / "index.html").read_bytes())
    assets["/install/installer.js"] = ("text/javascript; charset=utf-8", (INSTALL_DIR / "installer.js").read_bytes())
    platform = Path(os.environ.get("FM1_BASE_DIR", PROJECT_DIR / ".deps" / "fm1-base"))
    if not platform.is_absolute():
        platform = PROJECT_DIR / platform
    for name in UPDATER_FILES:
        source = platform / "web" / name
        if source.is_file():
            assets[f"/install/{name}"] = ("text/javascript; charset=utf-8", source.read_bytes())
    package = build / "playroom.fwsc"
    if not package.is_file():   # no device toolchain here (macOS needs Docker): use the cloud-built package from the repo
        package = PROJECT_DIR / "site" / "firmware" / "playroom.fwsc"
    if package.is_file():
        print(f"firmware {package.relative_to(PROJECT_DIR)}")
        assets["/firmware/playroom.fwsc"] = ("application/octet-stream", package.read_bytes())
    return assets


def serve(assets, port):
    class PreviewHandler(BaseHTTPRequestHandler):
        def do_HEAD(self):
            self.serve_asset(send_body=False)

        def do_GET(self):
            self.serve_asset(send_body=True)

        def serve_asset(self, send_body):
            path = unquote(urlsplit(self.path).path)
            if path in ("/", "/emu", "/install"):
                self.send_response(HTTPStatus.TEMPORARY_REDIRECT)
                self.send_header("Location", "/install/" if path == "/install" else "/emu/")
                self.end_headers()
                return

            entry = assets.get(path)
            if entry is None:
                self.send_error(HTTPStatus.NOT_FOUND)
                return

            content_type, body = entry
            self.send_response(HTTPStatus.OK)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            if send_body:
                self.wfile.write(body)

    with ThreadingHTTPServer(("127.0.0.1", port), PreviewHandler) as server:
        print(f"Playroom is ready at http://127.0.0.1:{server.server_port}/emu/", flush=True)
        server.serve_forever()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=PROJECT_DIR / "app" / "build")
    parser.add_argument("--port", type=int, default=8820)
    args = parser.parse_args()
    try:
        serve(load_assets(args.build), args.port)
    except KeyboardInterrupt:
        pass
    except OSError as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
