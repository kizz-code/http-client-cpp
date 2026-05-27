// ═════════════════════════════════════════════════════════════════════════════
// http_simple.cpp — SIMPLIFIED ALL-IN-ONE VERSION
//
// This is the same program as the full version but:
//   • Everything is in ONE file (easier to read and study)
//   • Extra-heavy comments explaining every concept
//   • Minimal code — only the core logic, nothing extra
//
// COMPILE:
//   Linux/Mac:  g++ -std=c++17 http_simple.cpp -o http_simple
//   Windows:    g++ -std=c++17 http_simple.cpp -o http_simple.exe -lws2_32
//
// RUN:
//   Linux/Mac:  ./http_simple example.com
//   Windows:    http_simple.exe example.com
// ═════════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// INCLUDES: We need different socket libraries depending on the OS
// ─────────────────────────────────────────────────────────────────────────────

#ifdef _WIN32
    #include <winsock2.h>          // Windows socket functions
    #include <ws2tcpip.h>          // getaddrinfo() for Windows
    #pragma comment(lib, "ws2_32.lib")  // Auto-link WinSock library
#else
    #include <sys/socket.h>        // socket(), connect(), send(), recv()
    #include <netdb.h>             // getaddrinfo() — hostname to IP lookup
    #include <unistd.h>            // close() — close a socket
    #include <arpa/inet.h>         // inet_ntop() — IP address to string
#endif

#include <iostream>  // cout, cerr — for printing
#include <string>    // std::string
#include <cstring>   // memset() — zero out memory

// Make Linux socket types match Windows naming for cleaner cross-platform code
#ifndef _WIN32
    typedef int SOCKET;
    #define INVALID_SOCKET (-1)
    #define SOCKET_ERROR   (-1)
    #define closesocket(s) close(s)
#endif


// ═════════════════════════════════════════════════════════════════════════════
// main() — EVERYTHING HAPPENS HERE
// ═════════════════════════════════════════════════════════════════════════════

int main(int argc, char* argv[]) {

    // ─────────────────────────────────────────────────────────────────────────
    // SETUP: Get host and path from command-line arguments
    // argc = how many arguments were given (including the program name itself)
    // argv = the actual argument strings
    // ─────────────────────────────────────────────────────────────────────────

    // Use "example.com" as default if no argument given
    std::string host = (argc >= 2) ? argv[1] : "example.com";
    std::string path = (argc >= 3) ? argv[2] : "/";
    std::string port = "80";  // Standard HTTP port — HTTPS uses 443

    std::cout << "Target: " << host << path << " (port " << port << ")\n\n";


    // ─────────────────────────────────────────────────────────────────────────
    // STEP 0 (Windows only): Initialize WinSock
    //
    // On Windows, you MUST call WSAStartup() before ANY socket operations.
    // On Linux/Mac, sockets work right away — no initialization needed.
    // This is a historical quirk of the Windows networking stack.
    // ─────────────────────────────────────────────────────────────────────────

#ifdef _WIN32
    WSADATA wsaData;
    // WSAStartup tells Windows: "I want to use WinSock version 2.2"
    // MAKEWORD(2,2) packs the version number into a 16-bit integer
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed!\n";
        return 1;
    }
    std::cout << "[WIN] WinSock initialized\n";
#endif


    // ─────────────────────────────────────────────────────────────────────────
    // STEP 1: DNS RESOLUTION using getaddrinfo()
    //
    // DNS = Domain Name System
    // It's the internet's "phone book" — converts "example.com" to "93.184.216.34"
    //
    // getaddrinfo() is modern and IPv6-compatible (better than old gethostbyname())
    // It takes a hostname + port, and returns a LINKED LIST of possible addresses
    // (A domain can have multiple IPs for load balancing!)
    // ─────────────────────────────────────────────────────────────────────────

    // "hints" = tell getaddrinfo what kind of address we want
    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));  // Zero out the struct (avoid garbage values)

    hints.ai_family   = AF_INET;      // AF_INET = IPv4 (use AF_UNSPEC for IPv4 or IPv6)
    hints.ai_socktype = SOCK_STREAM;  // TCP (reliable, ordered) vs SOCK_DGRAM (UDP)

    // "result" will point to the returned list of addresses
    struct addrinfo* result = nullptr;

    // THE KEY DNS CALL:
    // getaddrinfo("example.com", "80", &hints, &result)
    // → looks up example.com:80, puts results into the linked list at "result"
    int status = getaddrinfo(host.c_str(), port.c_str(), &hints, &result);

    if (status != 0) {
        // gai_strerror converts the error code to a human-readable message
        std::cerr << "DNS lookup failed: " << gai_strerror(status) << "\n";
        return 1;
    }

    // Print the resolved IP address (convert from binary to human-readable)
    char ip_str[INET_ADDRSTRLEN];  // Buffer to hold "255.255.255.255\0" (16 chars max)
    struct sockaddr_in* ipv4 = (struct sockaddr_in*)result->ai_addr;
    inet_ntop(AF_INET, &(ipv4->sin_addr), ip_str, INET_ADDRSTRLEN);
    std::cout << "[DNS] " << host << " → " << ip_str << "\n";


    // ─────────────────────────────────────────────────────────────────────────
    // STEP 2: CREATE A SOCKET
    //
    // A socket is the "phone" — the endpoint for network communication.
    // It's identified by a file descriptor (integer) on Linux, or SOCKET type on Windows.
    //
    // Analogy: socket() = buying a phone (before you dial anyone)
    // ─────────────────────────────────────────────────────────────────────────

    // socket() creates a new socket and returns a handle (file descriptor)
    // We use the values from getaddrinfo's result so they match
    SOCKET sockfd = socket(result->ai_family,    // AF_INET (IPv4)
                           result->ai_socktype,  // SOCK_STREAM (TCP)
                           result->ai_protocol); // 0 = auto (IPPROTO_TCP)

    if (sockfd == INVALID_SOCKET) {
        std::cerr << "Failed to create socket\n";
        freeaddrinfo(result);  // Always free the addrinfo list when done!
        return 1;
    }

    std::cout << "[SOCKET] Created (fd=" << sockfd << ")\n";


    // ─────────────────────────────────────────────────────────────────────────
    // STEP 3: TCP CONNECT (3-Way Handshake)
    //
    // TCP connections are established via a 3-way handshake:
    //   1. Client sends SYN  ("I want to connect")
    //   2. Server sends SYN-ACK ("OK, I acknowledge your request")
    //   3. Client sends ACK  ("Great, we're connected!")
    //
    // connect() does all 3 steps for us automatically.
    //
    // Analogy: connect() = dialing the phone number and waiting for them to pick up
    // ─────────────────────────────────────────────────────────────────────────

    // connect() uses the address info from getaddrinfo
    int conn = connect(sockfd,
                       result->ai_addr,        // Server's IP + port in binary format
                       (int)result->ai_addrlen); // Size of the address structure

    freeaddrinfo(result);  // We're done with the address info — free the memory now!

    if (conn == SOCKET_ERROR) {
        std::cerr << "Connection failed to " << host << ":" << port << "\n";
        closesocket(sockfd);
        return 1;
    }

    std::cout << "[TCP] Connected to " << host << ":" << port << "\n";


    // ─────────────────────────────────────────────────────────────────────────
    // STEP 4: BUILD THE HTTP GET REQUEST
    //
    // HTTP is a TEXT PROTOCOL — requests and responses are just formatted strings!
    //
    // A valid HTTP GET request looks EXACTLY like this:
    //
    //   GET / HTTP/1.1\r\n          ← Request line: METHOD PATH VERSION
    //   Host: example.com\r\n       ← Mandatory header in HTTP/1.1
    //   Connection: close\r\n       ← Tell server to close connection when done
    //   \r\n                        ← Empty line = "end of headers" signal
    //
    // CRITICAL RULES:
    //   • Every line ends with \r\n (not just \n)
    //   • \r = carriage return (ASCII 13), \n = newline (ASCII 10)
    //   • HTTP spec requires \r\n (Windows-style line endings)
    //   • The blank line \r\n at the end is MANDATORY — server waits for it!
    //
    // Analogy: This is like filling out a form letter with required fields
    // ─────────────────────────────────────────────────────────────────────────

    std::string request =
        "GET " + path + " HTTP/1.1\r\n"   // Request line
        "Host: " + host + "\r\n"          // Which website (required for virtual hosting)
        "Connection: close\r\n"           // Close connection after response (simplifies recv loop)
        "User-Agent: SimpleCppClient\r\n" // Identify our client
        "Accept: */*\r\n"                 // We accept any response format
        "\r\n";                           // BLANK LINE = end of headers (CRITICAL!)

    std::cout << "\n[REQUEST]\n" << request;


    // ─────────────────────────────────────────────────────────────────────────
    // STEP 5: SEND THE HTTP REQUEST
    //
    // send() writes bytes into the socket — they travel over the network to the server
    //
    // Parameters:
    //   sockfd         = our connected socket
    //   request.c_str() = the request text as a raw byte array
    //   request.size()  = how many bytes to send
    //   0               = no special flags
    //
    // Returns the number of bytes actually sent (should equal request.size())
    // ─────────────────────────────────────────────────────────────────────────

    int sent = send(sockfd, request.c_str(), (int)request.size(), 0);

    if (sent == SOCKET_ERROR) {
        std::cerr << "send() failed\n";
        closesocket(sockfd);
        return 1;
    }

    std::cout << "[SEND] Sent " << sent << " bytes\n";


    // ─────────────────────────────────────────────────────────────────────────
    // STEP 6: RECEIVE THE RESPONSE IN A LOOP
    //
    // WHY A LOOP? TCP is a STREAM protocol:
    //   • Data arrives in chunks of unpredictable size
    //   • A 10KB HTML page might arrive as 3 chunks of 3400 bytes each
    //   • We don't know the total size until the server closes the connection
    //
    // recv() reads whatever data has arrived so far:
    //   • Returns > 0: got some bytes, keep going
    //   • Returns = 0: server closed the connection → response is complete!
    //   • Returns < 0: error occurred
    //
    // "Connection: close" in our request ensures the server closes after responding,
    // which is our signal that we've received everything.
    // ─────────────────────────────────────────────────────────────────────────

    std::string full_response;     // We'll build the complete response here
    char buffer[4096];             // Temporary buffer for each chunk (4096 = 4KB)
    int bytes_received;

    std::cout << "[RECV] Receiving response";

    while (true) {
        // recv() reads up to 4095 bytes into buffer
        // The -1 leaves room for a null terminator
        bytes_received = recv(sockfd,
                              buffer,
                              sizeof(buffer) - 1,  // max bytes to read
                              0);                   // no special flags

        if (bytes_received > 0) {
            // Got some data — append it to our accumulator string
            buffer[bytes_received] = '\0';        // Null-terminate for safety
            full_response += buffer;              // Append to full response
            std::cout << ".";                     // Progress indicator
            std::cout.flush();                    // Force output now (not buffered)

        } else if (bytes_received == 0) {
            // SERVER CLOSED CONNECTION → Response is complete!
            // This is the normal "done" signal with "Connection: close"
            std::cout << "\n[RECV] Done! Server closed connection.\n";
            break;  // Exit the while loop

        } else {
            // recv() returned -1 → an error occurred
            std::cerr << "\n[ERROR] recv() failed\n";
            break;
        }
    }

    std::cout << "[RECV] Total: " << full_response.size() << " bytes\n";


    // ─────────────────────────────────────────────────────────────────────────
    // STEP 7: CLOSE THE SOCKET
    //
    // ALWAYS close the socket when done — even if errors occurred!
    // Sockets are limited system resources (like file handles).
    // If you forget to close them, you leak resources ("resource leak").
    //
    // closesocket() on Windows, close() on Linux — our macro handles both.
    // ─────────────────────────────────────────────────────────────────────────

    closesocket(sockfd);
    std::cout << "[SOCKET] Closed\n";


    // ─────────────────────────────────────────────────────────────────────────
    // STEP 8: PARSE THE RESPONSE — Split headers and body
    //
    // A raw HTTP response looks like:
    //
    //   HTTP/1.1 200 OK\r\n
    //   Content-Type: text/html\r\n
    //   Content-Length: 648\r\n
    //   \r\n                       ← THE SEPARATOR (blank line)
    //   <!doctype html>
    //   <html>...
    //
    // The "\r\n\r\n" sequence is the dividing line between headers and body.
    // Everything before it = headers, everything after = body (HTML, JSON, etc.)
    // ─────────────────────────────────────────────────────────────────────────

    // Find the blank line separator between headers and body
    const std::string SEPARATOR = "\r\n\r\n";
    size_t sep_pos = full_response.find(SEPARATOR);

    if (sep_pos == std::string::npos) {
        std::cerr << "Could not find header/body separator in response!\n";
        return 1;
    }

    // Split the response into two parts
    // substr(start, length) — extracts a substring
    std::string headers = full_response.substr(0, sep_pos);

    // Body starts AFTER the 4-character separator "\r\n\r\n"
    std::string body = full_response.substr(sep_pos + 4);


    // ─────────────────────────────────────────────────────────────────────────
    // STEP 9: EXTRACT THE STATUS CODE
    //
    // The first line of the headers is the "status line":
    //   "HTTP/1.1 200 OK"
    //              ^^^
    //           status code
    //
    // Common status codes:
    //   200 OK                  → Success! Content follows.
    //   301 Moved Permanently   → Resource has moved — check "Location" header
    //   302 Found               → Temporary redirect
    //   404 Not Found           → The URL doesn't exist on this server
    //   403 Forbidden           → Server refuses to serve this content
    //   500 Internal Server Error → Something broke on the server
    // ─────────────────────────────────────────────────────────────────────────

    // Extract just the first line of the headers section
    size_t first_newline = headers.find("\r\n");
    std::string status_line = headers.substr(0, first_newline);

    std::cout << "\n[STATUS LINE] " << status_line << "\n";

    // Parse the status code from "HTTP/1.1 200 OK"
    // We skip past "HTTP/1.1 " (9 characters) to get "200"
    // Then std::stoi() converts the string "200" to integer 200
    int status_code = 0;
    size_t code_start = status_line.find(' ');  // Find space after "HTTP/1.1"
    if (code_start != std::string::npos) {
        // Extract 3 characters starting after the space: "200"
        std::string code_str = status_line.substr(code_start + 1, 3);
        status_code = std::stoi(code_str);  // Convert "200" → 200
    }


    // ─────────────────────────────────────────────────────────────────────────
    // STEP 10: HANDLE STATUS CODES
    //
    // Different codes mean different things and require different actions:
    //   200 → show the content
    //   301/302 → tell user where to redirect
    //   404 → page not found
    //   403 → access denied
    // ─────────────────────────────────────────────────────────────────────────

    std::cout << "\n[RESULT]\n";
    std::cout << "══════════════════════════════════════\n";
    std::cout << "Status Code: " << status_code << "\n";

    if (status_code == 200) {
        std::cout << "✓ SUCCESS — Content received!\n";

    } else if (status_code == 301 || status_code == 302) {
        // Find the Location header to know where we're being redirected
        std::string location_search = "Location: ";
        size_t loc_pos = headers.find(location_search);

        std::cout << "↪ REDIRECT\n";
        if (loc_pos != std::string::npos) {
            size_t loc_end = headers.find("\r\n", loc_pos);
            std::string location = headers.substr(
                loc_pos + location_search.size(),
                loc_end - loc_pos - location_search.size()
            );
            std::cout << "  Redirect to: " << location << "\n";
            std::cout << "  (Make a new request to follow the redirect)\n";
        }

    } else if (status_code == 404) {
        std::cout << "✗ NOT FOUND — The page '" << path << "' doesn't exist\n";

    } else if (status_code == 403) {
        std::cout << "✗ FORBIDDEN — Access denied by server\n";

    } else {
        std::cout << "? Unknown status code: " << status_code << "\n";
    }


    // ─────────────────────────────────────────────────────────────────────────
    // DISPLAY THE RESULTS
    // ─────────────────────────────────────────────────────────────────────────

    // Print response headers (skip the status line)
    std::cout << "\n[HEADERS RECEIVED]\n";
    std::cout << "──────────────────────────────────────\n";
    size_t header_start = first_newline + 2;  // Skip past the status line
    std::cout << headers.substr(header_start) << "\n";

    // Print the body (first 1500 chars — HTML can be very long)
    std::cout << "[BODY] (first 1500 chars)\n";
    std::cout << "──────────────────────────────────────\n";
    size_t display_length = std::min(body.size(), (size_t)1500);
    std::cout << body.substr(0, display_length) << "\n";

    if (body.size() > 1500) {
        std::cout << "\n... [" << (body.size() - 1500) << " more bytes] ...\n";
    }


    // ─────────────────────────────────────────────────────────────────────────
    // CLEANUP (Windows only)
    // ─────────────────────────────────────────────────────────────────────────

#ifdef _WIN32
    WSACleanup();  // Release WinSock resources (pair with WSAStartup at the top)
#endif

    std::cout << "\n[DONE] Request complete!\n";
    return 0;
}


/*
 * ═══════════════════════════════════════════════════════════════════════════
 * INTERVIEW CHEAT SHEET — What every line does, in plain English
 * ═══════════════════════════════════════════════════════════════════════════
 *
 * Q: Why use getaddrinfo() instead of gethostbyname()?
 * A: getaddrinfo() is modern, thread-safe, and supports IPv6. gethostbyname()
 *    is deprecated and IPv4-only.
 *
 * Q: What is a socket file descriptor?
 * A: An integer that the OS assigns to identify a socket, similar to how files
 *    are identified by file descriptors. You pass it to send(), recv(), close().
 *
 * Q: Why do HTTP headers end with \r\n and not just \n?
 * A: The HTTP spec (RFC 7230) requires CRLF (\r\n) line endings.
 *    \r = ASCII 13 (Carriage Return), \n = ASCII 10 (Line Feed).
 *    Using just \n often works but is technically non-compliant.
 *
 * Q: Why do we recv() in a loop?
 * A: TCP is a stream protocol — data arrives in chunks of unpredictable size.
 *    A 50KB webpage might arrive in 15 separate chunks. We loop until recv()
 *    returns 0 (server closed connection = all data received).
 *
 * Q: What does "Connection: close" do?
 * A: HTTP/1.1 defaults to persistent connections (keep-alive). By sending
 *    "Connection: close", we tell the server to close the TCP connection after
 *    responding. This makes our recv() loop simple — when the server closes,
 *    recv() returns 0, and we know we have the complete response.
 *
 * Q: How do you split HTTP headers from body?
 * A: Search for the string "\r\n\r\n" — it's always the separator.
 *    Everything before it = headers, everything after = body.
 *
 * Q: What is the TCP 3-way handshake?
 * A: The connection setup process:
 *    1. Client → SYN    ("I want to connect, my sequence starts at X")
 *    2. Server → SYN-ACK ("OK, my sequence starts at Y, I acknowledge X")
 *    3. Client → ACK    ("I acknowledge Y, we're connected!")
 *    connect() performs all 3 steps automatically.
 *
 * Q: What happens if you don't call closesocket()/close()?
 * A: Resource leak! Sockets use OS resources (file descriptors). If you don't
 *    close them, they stay open until the process exits. Programs with many
 *    leaks can exhaust available file descriptors and crash.
 *
 * Q: What's the difference between send() and write()?
 * A: On Linux, write() works on sockets too (since sockets are file descriptors).
 *    send() is socket-specific and supports flags (MSG_DONTWAIT, MSG_OOB etc.).
 *    On Windows, write() doesn't work on sockets — you MUST use send().
 *
 * Q: What is AF_INET vs AF_INET6?
 * A: AF_INET = Address Family Internet (IPv4) — 32-bit addresses like 93.184.216.34
 *    AF_INET6 = IPv6 — 128-bit addresses like 2606:2800:220:1:248:1893:25c8:1946
 *    AF_UNSPEC = "I don't care, give me either" — getaddrinfo picks the best
 *
 * Q: What is SOCK_STREAM vs SOCK_DGRAM?
 * A: SOCK_STREAM = TCP: reliable, ordered, connection-based, bi-directional
 *    SOCK_DGRAM  = UDP: unreliable, unordered, connectionless, faster
 *    HTTP uses TCP (SOCK_STREAM) because reliability matters for web pages.
 * ═══════════════════════════════════════════════════════════════════════════
 */
