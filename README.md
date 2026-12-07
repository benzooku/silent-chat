# silent-chat

A peer to peer chat client in C++20. Dear ImGui and GLFW for the GUI, Boost.Asio over UDP for the wire.

No server, no account. Two instances, one reachable address, and they talk directly.

## Build

Needs CMake 3.20+, a C++20 compiler, GLFW 3 and OpenGL headers. Boost 1.85 is downloaded by CMake on the first configure, which takes a while (a couple of GB and several minutes).

```sh
git clone --recurse-submodules git@github.com:benzooku/silent-chat.git
cd silent-chat
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
```

The `--recurse-submodules` matters: `imgui` is a submodule, and without it the build fails on missing sources.

## Run

```sh
./build/p2p_client --port 48932
```

| Flag | Meaning |
|---|---|
| `--port`, `-p` | Local port to listen on. Default `48932`. |
| `--ipv6`, `-6` | Listen on IPv6 instead of IPv4. |
| `--help`, `-h` | Usage. |

Type the peer's address and port into the fields at the top of the window and press Enter, then type messages in the box at the bottom.

At least one side has to be reachable: the same LAN, or a port forwarded on one end. The side behind NAT dials out, and the far end answers to the source address it actually sees, so you only need to enter the address on one machine.

## Test

```sh
./build/net_selftest
```

Spins up peers on loopback and checks that text crosses in both directions, that a 900 byte message survives, and that an unknown sender gets adopted as the peer. Prints `ALL PASS` and exits 0 on success.

## Limits

- No rendezvous server, so two peers both behind symmetric NAT cannot connect.
- IPv4 by default. `--ipv6` works, and the v6 socket also accepts v4-mapped traffic.
- One peer at a time. There is no session or contact list.
- Text only. The `eFile` and `eLongText` message types exist in the enum but nothing sends them.
- Messages are not encrypted. Anyone on the path can read them.
