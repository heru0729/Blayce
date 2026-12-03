"""Small TLS-terminating HTTP/1.1 reverse proxy used by verify-tls.ps1.

This is intentionally dependency-free. It terminates TLS, forwards requests to
the loopback NEXUS API server, streams responses (including SSE) without
buffering, and adds X-Forwarded-* headers. It is a verification aid, not a
production web server.
"""

import argparse
import http.client
import http.server
import socket
import socketserver
import ssl
import sys
import threading

HOP_BY_HOP = {
    "connection",
    "keep-alive",
    "proxy-authenticate",
    "proxy-authorization",
    "te",
    "trailers",
    "transfer-encoding",
    "upgrade",
}


class ProxyHandler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    server_version = "NexusTlsProxy/1.0"

    def log_message(self, fmt, *args):
        sys.stdout.write("proxy " + (fmt % args) + "\n")
        sys.stdout.flush()

    def do_GET(self):
        self.forward()

    def do_POST(self):
        self.forward()

    def do_OPTIONS(self):
        self.forward()

    def forward(self):
        self.log_message("%s %s", self.command, self.path)
        length = 0
        raw_length = self.headers.get("Content-Length")
        if raw_length:
            try:
                length = int(raw_length)
            except ValueError:
                self.send_error(400, "invalid Content-Length")
                return
        body = self.rfile.read(length) if length else None

        headers = {}
        for name, value in self.headers.items():
            if name.lower() not in HOP_BY_HOP:
                headers[name] = value
        headers["Connection"] = "close"
        headers["X-Forwarded-Proto"] = "https"
        client_ip = self.client_address[0]
        previous = headers.get("X-Forwarded-For")
        headers["X-Forwarded-For"] = (
            f"{previous}, {client_ip}" if previous else client_ip
        )
        headers["X-Forwarded-Host"] = self.headers.get("Host", "unknown")

        connection = None
        try:
            connection = http.client.HTTPConnection(
                self.server.upstream_host, self.server.upstream_port, timeout=120
            )
            connection.request(self.command, self.path, body=body, headers=headers)
            response = connection.getresponse()

            self.send_response_only(response.status, response.reason)
            response_length = None
            for name, value in response.getheaders():
                lower = name.lower()
                if lower in HOP_BY_HOP:
                    continue
                if lower == "content-length":
                    response_length = value
                self.send_header(name, value)
            self.send_header("X-NEXUS-TLS-Proxy", "1")
            self.send_header("Connection", "close")
            if response_length is None:
                self.send_header("Transfer-Encoding", "chunked")
            self.end_headers()

            self.close_connection = True
            if response_length is None:
                while True:
                    chunk = response.read1(4096)
                    if not chunk:
                        break
                    self.wfile.write(
                        ("%x\r\n" % len(chunk)).encode("ascii") + chunk + b"\r\n"
                    )
                    self.wfile.flush()
                self.wfile.write(b"0\r\n\r\n")
                self.wfile.flush()
            else:
                while True:
                    chunk = response.read1(4096)
                    if not chunk:
                        break
                    self.wfile.write(chunk)
                    self.wfile.flush()
        except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
            pass
        except Exception as error:
            sys.stdout.write(f"proxy upstream error: {error}\n")
            sys.stdout.flush()
            try:
                self.send_error(502, "upstream unavailable")
            except Exception:
                pass
        finally:
            if connection is not None:
                connection.close()


class ProxyServer(http.server.ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = True

    def __init__(self, address, handler, context, upstream):
        self.tls_context = context
        self.upstream_host, self.upstream_port = upstream
        super().__init__(address, handler)

    def server_bind(self):
        # Avoid HTTPServer's reverse-DNS lookup; a host-only address can block
        # startup for a long time on Windows.
        socketserver.TCPServer.server_bind(self)
        host, port = self.server_address[:2]
        self.server_name = host
        self.server_port = port

    def get_request(self):
        sock, address = super().get_request()
        return self.tls_context.wrap_socket(sock, server_side=True), address


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("certificate")
    parser.add_argument("key")
    parser.add_argument("listen_port", type=int)
    parser.add_argument("upstream_port", type=int)
    parser.add_argument("--bind", default="127.0.0.1")
    parser.add_argument("--upstream-host", default="127.0.0.1")
    args = parser.parse_args()

    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(args.certificate, args.key)
    server = ProxyServer(
        (args.bind, args.listen_port),
        ProxyHandler,
        context,
        (args.upstream_host, args.upstream_port),
    )
    print(
        f"TLS reverse proxy listening on https://{args.bind}:{args.listen_port}"
        f" -> http://{args.upstream_host}:{args.upstream_port}",
        flush=True,
    )
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
