"""Tests the in-game updater on a PC: python3 tools/update_test.py path/to/any/MinersHaven3D.cia
Needs gcc, libcurl4-openssl-dev, libjansson-dev, libmbedtls-dev."""
import hashlib, http.server, json, os, socketserver, subprocess, sys, tempfile, threading, time
cia = bytearray(open(sys.argv[1], "rb").read())
at = sum((n + 63) & ~63 for n in (int.from_bytes(cia[o:o + 4], "little") for o in (0, 8, 12)))
cia[at + 0x1DC:at + 0x1DE] = (1024 + 8 * 16).to_bytes(2, "big")   # call it V1.8.0, whichever version it is
cia = bytes(cia)
def asset(name, path, port): return {"name": name, "size": len(cia), "digest": "sha256:" + hashlib.sha256(cia).hexdigest(),
                                     "browser_download_url": f"http://127.0.0.1:{port}/{path}"}
def rel(tag, assets, **k): return dict({"tag_name": tag, "draft": False, "prerelease": False, "assets": assets, "body": '"tag_name": "v9.9.9"'}, **k)
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, body, code=200, length=None):
        self.send_response(code); self.send_header("Content-Length", str(len(body) if length is None else length)); self.end_headers()
        self.wfile.write(body)
    def do_GET(self):
        p, port = self.path.strip("/"), self.server.server_address[1]
        good, debug = asset("MinersHaven3D.V1.8.0.cia", "file/MinersHaven3D.V1.8.0.cia", port), asset("3DMH.Dev.Debug.Build.V1.8.0.3dsx", "debug", port)
        try:
            if p == "list": self.send(json.dumps([rel("tag", [debug]), rel("v1.6.0", [asset("MinersHaven3D.V1.6.0.cia", "old", port)]), rel("v1.8.0", [debug, good], body="notes 1.8.0")]).encode())
            elif p == "odd":
                nodigest = dict(good); nodigest.pop("digest")
                self.send(json.dumps([rel("v1.9.0", [debug]), rel("v1.9.1", [good], draft=True), rel("v1.9.2", [good], prerelease=True),
                                      rel("v1.9.3", [nodigest]), rel("v1.9.4", [dict(good, browser_download_url="ftp://x/a.cia")]), rel("v1.9.5", None), rel("v1.9.6", [good], body=None, tag_name=7), {}, 3]).encode())
            elif p == "html": self.send(b"<html>Sign in to this Wi-Fi</html>")
            elif p in ("403", "404"): self.send(b"no", int(p))
            elif p == "empty": self.send(b"")
            elif p == "endless": self.send(b"[" + b" " * (3 << 20))
            elif p.startswith("file/"): self.send(cia)
            elif p == "cut": self.send(cia[:len(cia) // 2], length=len(cia)); self.close_connection = True
            elif p == "short": self.send(cia[:-1000])
            elif p == "flip": self.send(cia[:1000000] + bytes([cia[1000000] ^ 1]) + cia[1000001:])
            elif p == "long": self.send(cia + b"x")
            elif p == "stall": self.send(cia[:100000], length=len(cia)); time.sleep(25)
        except OSError: pass
class S(socketserver.ThreadingMixIn, http.server.HTTPServer): daemon_threads = True
s = S(("127.0.0.1", 0), H); threading.Thread(target=s.serve_forever, daemon=True).start()
here = os.path.dirname(os.path.abspath(__file__))
with tempfile.TemporaryDirectory() as d:
    subprocess.check_call(["gcc", "-g", "-Wall", "-Wextra", "-fsanitize=address,undefined", here + "/update_test.c", here + "/../source/cacerts.c",
                           "-lcurl", "-ljansson", "-lmbedx509", "-lmbedcrypto", "-o", d + "/t"])
    env = {k: v for k, v in os.environ.items() if "proxy" not in k.lower()}
    sys.exit(subprocess.call([d + "/t", f"http://127.0.0.1:{s.server_address[1]}"], env=env))
