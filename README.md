# HTTP Client — Raw TCP Sockets in C++

A command-line HTTP client built from scratch using raw TCP sockets — no libcurl, no HTTP library.

## What This Project Demonstrates
- DNS resolution using `getaddrinfo()`
- TCP socket creation and connection (`socket()` + `connect()`)
- Manual HTTP/1.1 GET request construction with `\r\n\r\n`
- Response receiving with `recv()` loop until connection close
- Parsing response headers and body (split at `\r\n\r\n`)
- Handling status codes: 200, 301, 302, 404, 403, 500
- Cross-platform support (Windows + Linux)

## Folder Structure
```
http_client/
├── src/
│   ├── main.cpp          ← Argument parsing, entry point
│   ├── http_client.h     ← Class declaration, HttpResponse struct
│   ├── http_client.cpp   ← All socket logic (DNS, connect, send, recv, parse)
│   └── http_simple.cpp   ← Single-file beginner-friendly version
├── Makefile              ← Linux/Mac build
├── build.bat             ← Windows build
└── README.md
```

## How to Build & Run

### Linux / Mac
```bash
make              # Build
./http_client example.com         # Fetch homepage
./http_client example.com /about  # Fetch specific path
./http_client neverssl.com        # Another test site (no HTTPS redirect)
```

### Windows (MinGW/g++)
```
build.bat
http_client.exe example.com
http_client.exe neverssl.com /
```

### Manual compile (single file — beginner version)
```bash
# Linux
g++ -std=c++17 src/http_simple.cpp -o http_simple
./http_simple example.com

# Windows
g++ -std=c++17 src/http_simple.cpp -o http_simple.exe -lws2_32
http_simple.exe example.com
```

## Example Output
```
═══════════════════════════════════════════════
   Simple HTTP Client — Built with Raw Sockets
   No libcurl, No HTTP library — Pure C++
═══════════════════════════════════════════════

╔══════════════════════════════════════════╗
║  HTTP GET Request                        ║
╚══════════════════════════════════════════╝
Host: example.com  Path: /  Port: 80

[DNS]    Resolved example.com → 93.184.216.34
[SOCKET] Created socket (fd=3)
[TCP]    Connected to example.com:80

[REQUEST SENT]
─────────────────────────────────────
GET / HTTP/1.1\r\n
Host: example.com\r\n
Connection: close\r\n
User-Agent: SimpleCppHttpClient/1.0\r\n
Accept: */*\r\n
\r\n
─────────────────────────────────────

[HTTP] Sent 106 bytes
[TCP]  Server closed connection. Transfer complete.
[HTTP] Received 1256 bytes total
[PARSE] Status line: HTTP/1.1 200 OK

[STATUS] 200 OK — Request successful!
[SOCKET] Connection closed

Status: 200 OK
Headers: 8 received
Body size: 648 bytes

[RESPONSE HEADERS]
content-type: text/html; charset=UTF-8
content-length: 648
server: ECS (dcb/7F5B)
last-modified: Thu, 17 Oct 2019 07:18:26 GMT
...

[RESPONSE BODY]
<!doctype html>
<html>
<head>
    <title>Example Domain</title>
...
```

## HTTP Protocol Flow (The Core Concept)

```
CLIENT                                    SERVER
  |                                          |
  |  [DNS] getaddrinfo("example.com")        |
  |  → returns IP: 93.184.216.34            |
  |                                          |
  |  [TCP] socket() + connect()              |
  |  ── SYN ────────────────────────────→   |
  |  ←─ SYN-ACK ──────────────────────────  |
  |  ── ACK ────────────────────────────→   |
  |  (TCP connection established)            |
  |                                          |
  |  [HTTP] send() request:                  |
  |  ── "GET / HTTP/1.1\r\n           →     |
  |      Host: example.com\r\n              |
  |      Connection: close\r\n              |
  |      \r\n"                              |
  |                                          |
  |  [HTTP] recv() loop:                     |
  |  ← "HTTP/1.1 200 OK\r\n          ──    |
  |      Content-Type: text/html\r\n        |
  |      \r\n                               |
  |      <!doctype html>..."                |
  |  ← [more chunks...]               ──    |
  |  ← [FIN] connection closed        ──    |
  |                                          |
  |  [PARSE] Find \r\n\r\n separator        |
  |  → headers = everything before          |
  |  → body    = everything after           |
```

## Key Interview Questions This Project Answers

| Question | Answer from this code |
|---|---|
| What is a socket? | File descriptor from `socket()` — OS handle for network I/O |
| What is `getaddrinfo()`? | Modern DNS resolver; converts hostname→IP |
| Why `recv()` in a loop? | TCP is a stream — data arrives in unpredictable chunks |
| How does HTTP end headers? | `\r\n\r\n` blank line separates headers from body |
| What is `Connection: close`? | Tells server to close TCP after response — our "done" signal |
| What is the 3-way handshake? | SYN → SYN-ACK → ACK, performed by `connect()` |

## Sites to Test Against
- `neverssl.com` — Always HTTP (never redirects to HTTPS)
- `httpbin.org/get` — Returns JSON with your request info
- `example.com` — IANA's example domain (may redirect to HTTPS)

> **Note:** HTTPS (port 443) requires TLS/SSL encryption. This client handles plain HTTP only.
> For HTTPS, you'd need OpenSSL or a similar TLS library.
