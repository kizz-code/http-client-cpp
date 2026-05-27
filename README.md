# HTTP Client in C++

A command line tool that fetches web pages using raw TCP sockets.
No libcurl or any HTTP library used — everything is built manually.

## What it does
- Connects to any website using TCP sockets
- Manually sends a HTTP/1.1 GET request
- Parses the response and separates headers from body
- Handles status codes like 200, 301 and 404

## Why I built this
I wanted to understand how HTTP actually works at the socket level
instead of just using a library that hides everything.
Building this taught me how DNS resolution, TCP connections and
HTTP request/response format actually work under the hood.

## Run
Windows: `http_client.exe neverssl.com`
Linux: `./http_client neverssl.com`