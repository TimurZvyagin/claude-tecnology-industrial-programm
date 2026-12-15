"""Local HTTP site for demonstrating CacheProxy without internet access."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from itertools import count


class DemoSite(BaseHTTPRequestHandler):
    visits = count(1)

    def do_GET(self):
        body = f"Origin request #{next(self.visits)}: {self.path}\n".encode()
        self.send_response(200)
        self.send_header("Content-Type", "text/plain; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        policy = "no-store" if self.path == "/private" else "public, max-age=60"
        self.send_header("Cache-Control", policy)
        self.end_headers()
        self.wfile.write(body)


if __name__ == "__main__":
    with ThreadingHTTPServer(("127.0.0.1", 9000), DemoSite) as site:
        print("Demo site: http://127.0.0.1:9000/ (Ctrl+C to stop)", flush=True)
        try:
            site.serve_forever()
        except KeyboardInterrupt:
            pass
