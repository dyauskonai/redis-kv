# redis-kv

A small in-memory key-value server written in C++17, inspired by [Build Your Own Redis](https://build-your-own.org/redis/01_intro_redis).

## Run on macOS or Linux

```sh
c++ -std=c++17 -Wall -Wextra server.cpp -o server
./server
```

## Try it

Paste this into a second terminal with Python 3 installed.

```sh
python3 - <<'PY'
import socket

with socket.create_connection(("127.0.0.1", 1234)) as s:
    for cmd in [b"SET name Ada", b"GET name", b"DEL name", b"GET name"]:
        s.sendall(len(cmd).to_bytes(4, "big") + cmd)
        size = int.from_bytes(s.recv(4, socket.MSG_WAITALL), "big")
        print(s.recv(size, socket.MSG_WAITALL).decode())
PY
```

Expected output is `OK`, `VALUE Ada`, `1`, then `NIL`.

Each request and reply starts with a 4-byte big-endian payload length. Requests can contain up to 64 KiB. Keys cannot contain spaces. Values can.

The server handles one local connection at a time and loses all data on exit. It uses a custom protocol, so redis-cli won't work.
