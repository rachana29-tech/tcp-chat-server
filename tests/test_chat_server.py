"""End-to-end tests: start the real server binary and talk to it over TCP sockets.

Run with `make test` (needs Python 3, no extra packages).
"""
import os
import socket
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
SERVER = os.path.join(HERE, "..", "chat_server")
PORT = 5599
MAX_CLIENTS = 3


class Client:
    def __init__(self):
        self.sock = socket.create_connection(("127.0.0.1", PORT), timeout=3)
        self.buf = b""

    def send(self, text):
        self.sock.sendall((text + "\n").encode())

    def read_line(self):
        while b"\n" not in self.buf:
            chunk = self.sock.recv(1024)
            if not chunk:
                raise ConnectionError("server closed the connection")
            self.buf += chunk
        line, self.buf = self.buf.split(b"\n", 1)
        return line.decode()

    def expect(self, text):
        line = self.read_line()
        assert text in line, f"expected {text!r}, got {line!r}"
        return line

    def join(self, name):
        self.expect("Enter your name")
        self.send(name)
        self.expect(f"Hi {name}")
        return self

    def close(self):
        self.sock.close()


def wait_for_server():
    for _ in range(50):
        try:
            socket.create_connection(("127.0.0.1", PORT), timeout=0.2).close()
            return
        except OSError:
            time.sleep(0.1)
    raise RuntimeError("server did not start")


def test_broadcast_reaches_others_but_not_sender():
    a, b = Client().join("alice"), Client().join("bob")
    a.expect("bob joined")
    a.send("hello everyone")
    b.expect("[alice] hello everyone")
    a.send("/list")
    a.expect("Online:")  # proves alice did NOT get her own message back first
    a.close(); b.close()
    time.sleep(0.2)


def test_duplicate_and_invalid_names_are_rejected():
    a = Client().join("carol")
    b = Client()
    b.expect("Enter your name")
    b.send("carol")
    b.expect("is taken")
    b.send("bad name!")
    b.expect("Invalid name")
    b.send("dave")
    b.expect("Hi dave")
    a.close(); b.close()
    time.sleep(0.2)


def test_server_full_rejects_extra_client():
    clients = [Client().join(f"user{i}") for i in range(MAX_CLIENTS)]
    extra = Client()
    extra.expect("Enter your name")
    extra.send("onetoomany")
    extra.expect("Server full")
    for c in clients + [extra]:
        c.close()
    time.sleep(0.2)


def test_abrupt_disconnect_is_announced_and_frees_slot():
    a, b = Client().join("erin"), Client().join("frank")
    a.expect("frank joined")
    b.sock.close()  # no /quit: simulates a crashed client or dropped network
    a.expect("frank left")
    c = Client().join("frank")  # the name and the slot are free again
    a.expect("frank joined")
    a.close(); c.close()
    time.sleep(0.2)


def test_message_split_across_packets_arrives_whole():
    a, b = Client().join("gina"), Client().join("hari")
    a.expect("hari joined")
    b.sock.sendall(b"split ")
    time.sleep(0.1)
    b.sock.sendall(b"message\n")
    a.expect("[hari] split message")
    a.close(); b.close()
    time.sleep(0.2)


def test_concurrent_senders_do_not_lose_messages():
    listener = Client().join("listener")
    senders = [Client().join(f"s{i}") for i in range(MAX_CLIENTS - 1)]
    for _ in senders:
        listener.read_line()  # "* sX joined"
    per_sender = 50

    def blast(client, idx):
        for n in range(per_sender):
            client.send(f"msg {idx}-{n}")

    threads = [threading.Thread(target=blast, args=(c, i)) for i, c in enumerate(senders)]
    for t in threads: t.start()
    for t in threads: t.join()

    received = [listener.read_line() for _ in range(per_sender * len(senders))]
    for i in range(len(senders)):
        mine = [r for r in received if r.startswith(f"[s{i}] msg {i}-")]
        assert len(mine) == per_sender, f"sender {i}: got {len(mine)} of {per_sender}"
        # TCP keeps each sender's messages in order
        assert mine == [f"[s{i}] msg {i}-{n}" for n in range(per_sender)]
    for c in senders + [listener]:
        c.close()
    time.sleep(0.2)


if __name__ == "__main__":
    server = subprocess.Popen([SERVER, str(PORT), str(MAX_CLIENTS)], stdout=subprocess.DEVNULL)
    failed = 0
    try:
        wait_for_server()
        tests = [(n, f) for n, f in globals().items() if n.startswith("test_")]
        for name, fn in tests:
            try:
                fn()
                print(f"PASS  {name}")
            except Exception as e:  # report and keep going
                failed += 1
                print(f"FAIL  {name}: {e}")
        print(f"\n{len(tests) - failed}/{len(tests)} tests passed")
    finally:
        server.terminate()
        server.wait()
    sys.exit(1 if failed else 0)
