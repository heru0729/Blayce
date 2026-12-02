import socket
import ssl
import sys
import threading

CERT = sys.argv[1]
KEY = sys.argv[2]
LISTEN_PORT = int(sys.argv[3])
UPSTREAM_PORT = int(sys.argv[4])


def pump(source, destination):
    try:
        while True:
            data = source.recv(16384)
            if not data:
                break
            destination.sendall(data)
    except Exception:
        pass
    finally:
        try:
            destination.shutdown(socket.SHUT_WR)
        except Exception:
            pass


def handle(tls):
    upstream = socket.create_connection(("127.0.0.1", UPSTREAM_PORT))
    first = threading.Thread(target=pump, args=(tls, upstream), daemon=True)
    second = threading.Thread(target=pump, args=(upstream, tls), daemon=True)
    first.start()
    second.start()
    first.join()
    second.join()
    upstream.close()
    tls.close()


context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
context.load_cert_chain(CERT, KEY)
listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
listener.bind(("127.0.0.1", LISTEN_PORT))
listener.listen(32)
print(f"TLS tunnel listening on https://127.0.0.1:{LISTEN_PORT}", flush=True)
while True:
    client, _ = listener.accept()
    try:
        tls = context.wrap_socket(client, server_side=True)
    except Exception as error:
        print(f"TLS handshake failed: {error}", flush=True)
        client.close()
        continue
    threading.Thread(target=handle, args=(tls,), daemon=True).start()
