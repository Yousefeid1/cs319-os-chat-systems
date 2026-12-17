# CS319 Operating Systems — two chat systems in C

مشروع مادة CS319 (أنظمة التشغيل): نظامين شات بلغة C، واحد بـ TCP sockets و threads وواحد بـ shared memory و semaphores، وكل واحد ليه عميل console وعميل GTK3.

Course project for CS319 Operating Systems, Fall 2026 (EELU, Faculty of Computers and Information). The brief asked for two chat systems with a simple GUI: one built on sockets and multithreading that works across machines, and one built on shared memory with semaphores on a single machine.

Course group project; the code and documentation published here are the version prepared by Yousef Eid Abdelmongy.

## The two systems

### System 1 — sockets and threads

`src/server.c`, `src/client.c`, `src/gui_client.c`

A multithreaded TCP server on port 8080. One thread per connected client, a mutex around the table of connected users, and every message is broadcast from the thread that received it.

- A client's first line is `NAME <name>`, which registers it. The server adds the sender's name to every message, so a client cannot post under someone else's name.
- TCP is a byte stream with no message boundaries, so the server buffers what it reads per connection and splits on `\n`.
- `SIGPIPE` is ignored, so a client that disappears mid-write cannot take the server down.
- A message that starts with `@name ` goes to that one user; everything else is broadcast to the others.
- `client.c` is the console client and `gui_client.c` the GTK3 one. Both run a receive thread that appends incoming lines to the screen.

### System 2 — shared memory and semaphores

`src/shmchat.c`, `src/gui.c`

Both processes attach the same SysV shared memory segment (key 1234) and take a SysV semaphore (key 1235) around every read and write. The segment holds a message count and 100 slots of 256 bytes. Each client remembers the index of the last message it printed and prints only what is new, which is why the two programs must agree on the slot count and the layout of the struct.

Single machine by design: the segment lives in that machine's kernel.

## Build

System 1:

```bash
cd src
gcc server.c -o server -pthread
gcc client.c -o client -pthread
gcc gui_client.c -o gui_client -pthread $(pkg-config --cflags --libs gtk+-3.0)
```

System 2:

```bash
cd src
gcc shmchat.c -o shmchat -pthread
gcc gui.c -o gui -pthread $(pkg-config --cflags --libs gtk+-3.0)
```

The GTK clients need the GTK3 development headers, `sudo apt install libgtk-3-dev` on Ubuntu.

## Run

System 1 — the server on one machine, clients on any machine that can reach it:

```bash
./server                    # machine A
./client 192.168.1.10       # console client
./gui_client 192.168.1.10   # GTK client
```

The IP argument defaults to `127.0.0.1` when omitted.

System 2 — every process on the same machine:

```bash
./shmchat
./gui
```

Remove the IPC objects after a run, or the next run will find the old segment and semaphore:

```bash
ipcs -m               # find the segment created for key 1234
ipcrm -m <shmid>
ipcs -s
ipcrm -s <semid>
```

## Protocol (System 1)

One line per message, terminated by `\n`.

| Direction | Line | Meaning |
|---|---|---|
| client → server | `NAME <name>` | first line, registers the user |
| client → server | `<text>` | broadcast to every other user |
| client → server | `@<name> <text>` | private message to that user only |
| server → client | `<name>: <text>` | a broadcast |
| server → client | `[private] <name>: <text>` | a private message you received |
| server → client | `[private to <name>] <text>` | a copy of what you sent |
| server → client | `[server] ...` | join, leave and error notices |

## Repository layout

```
.
├── src/
│   ├── server.c        System 1: multithreaded TCP server, port 8080
│   ├── client.c        System 1: console client
│   ├── gui_client.c    System 1: GTK3 client
│   ├── shmchat.c       System 2: console client over shared memory
│   └── gui.c           System 2: GTK3 client over shared memory
└── docs/
    └── OS_Project_Documentation_CS319_Fall2026.pdf
```

`docs/OS_Project_Documentation_CS319_Fall2026.pdf` is the 35-page report: the design of both systems, the protocol, the source listings, the test table and screenshots.

## What was checked when this repository was put together

- `server.c`, `client.c` and `shmchat.c` compile with `gcc 11.4` and `-pthread`, no errors.
- The socket system was run on one machine with the server and two console clients: both clients joined, a broadcast from one arrived at the other, a private message to a name that was not online was refused by the server with `[server] no user named ...`, and the join and leave notices arrived. The test used port 18080 because 8080 was taken on that machine; the sources here still use 8080.
- The two GTK clients were not rebuilt for this upload, because the machine used had no GTK development headers. They were built and run on Ubuntu with `libgtk-3-dev` during the project, and the demo clips recorded then show both windows.
- The shared-memory pair was not re-run for this upload. The demo clip for it shows two `shmchat` terminals and then the GTK window.
- The two demo clips (`system1_sockets.mp4` and `system2_shared_memory.mp4`) are part of the course submission and are not stored in this repository.
- The socket system is meant to work across machines, but the check above was on a single machine. Behaviour over two hosts comes from the project's own runs, not from a test done here.

## Note on the two shared-memory programs

`shmchat.c` and `gui.c` share the same struct, the same keys and the same slot count (100). If you change one of them, change the other, or the two will read each other's memory wrongly.
