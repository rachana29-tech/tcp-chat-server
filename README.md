# Multi-Threaded TCP Chat Server (C++)

A terminal chat room built from scratch on **POSIX TCP sockets** in modern C++ (C++17). The server handles **up to 10 clients at once** using a **thread-per-client** model, with all shared state protected by a mutex.

![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C) ![Linux | macOS](https://img.shields.io/badge/platform-Linux%20%7C%20macOS-lightgrey)

```
$ ./chat_client
Welcome! Enter your name:
rachana
Hi rachana! Commands: /list, /quit
* arjun joined the chat
[arjun] hey, is the build green?
yes, all tests pass
```

## Features

- Real-time broadcast: each message goes to everyone except the sender
- Nicknames, checked for valid characters and uniqueness
- A configurable client limit (default 10); extra clients get a polite "Server full"
- `/list` shows who is online, `/quit` leaves
- Handles abrupt disconnects (a closed terminal or dropped network): the client is removed, others are told, and the slot is freed
- Correct TCP framing: messages split across packets, or several in one packet, are rebuilt into whole lines
- Hardening: limits line length, ignores `SIGPIPE`, retries on `EINTR`, and handles partial `send()`
- End-to-end tests, also run clean under **ThreadSanitizer** (no data races)

## How it works

```
             accept()
 client ───────────────► main thread ──spawns──► client thread 1 ─┐
 client ───────────────►             ──spawns──► client thread 2 ─┼─► broadcast()
 client ───────────────►             ──spawns──► client thread N ─┘        │
                                                                           ▼
                                                   std::map<fd, name> clients_
                                                   (guarded by std::mutex)
```

- **`ChatServer`** owns the listening socket and the map of connected clients.
- **`run()`** loops on `accept()`. Each new connection gets its own `std::thread`, so a slow or idle client never blocks the others.
- **`handleClient()`** runs per client: it asks for a name, relays messages, and always cleans up when the loop ends, however the client left.
- **`registerClient()`** checks the client limit and name uniqueness **and** inserts the client under a single lock. If they were separate steps, two clients joining at the same moment could both take the last free slot (a check-then-act race).
- **`LineReader`** buffers bytes from `recv()` until a full `\n`-terminated line arrives, because TCP is a byte stream, not a message stream.

## Build and run

Needs a C++17 compiler (g++ or clang++) on Linux or macOS. On Windows, use WSL.

```bash
make                       # builds chat_server and chat_client
./chat_server 5555 10      # port, max clients (both optional)
```

In other terminals:

```bash
./chat_client 127.0.0.1 5555
```

You can also connect with `nc 127.0.0.1 5555` or `telnet`.

## Tests

```bash
make test
```

`tests/test_chat_server.py` starts the real server binary and drives it over sockets (Python 3, no extra packages):

| Test | What it checks |
|---|---|
| broadcast | messages reach other clients, not the sender |
| names | duplicate and invalid names are rejected, then a valid one is accepted |
| server full | the (N+1)th client is turned away |
| abrupt disconnect | a client that drops without `/quit` is announced and its slot and name are freed |
| split packets | a message sent in two TCP packets arrives as one line |
| concurrency | several clients sending 50 messages each at once: nothing lost, and each sender's order kept |

To check for data races:

```bash
g++ -std=c++17 -g -fsanitize=thread -pthread src/server_main.cpp src/chat_server.cpp src/socket_utils.cpp -o chat_server
make test
```

## Project structure

```
src/
  chat_server.h/.cpp    server class: accept loop, client threads, broadcast
  socket_utils.h/.cpp   sendAll() and LineReader (TCP framing)
  server_main.cpp       server entry point
  client_main.cpp       client: one thread reads the socket, main thread reads the keyboard
tests/
  test_chat_server.py   end-to-end tests
Makefile
```

## What I'd improve next

- Switch from thread-per-client to `epoll`/`poll` to handle thousands of clients
- Private messages (`/msg name text`) and chat rooms
- TLS encryption
