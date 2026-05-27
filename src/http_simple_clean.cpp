// ═══════════════════════════════════════════════════════════════
// http_simple_clean.cpp — HTTP Client (Clean + Interview Ready)
//
// What this program does in plain English:
//   1. Takes a website name like "neverssl.com"
//   2. Finds its IP address using DNS
//   3. Opens a TCP connection to it
//   4. Sends a manually written HTTP GET request
//   5. Receives the response in chunks
//   6. Splits headers and body at \r\n\r\n
//   7. Prints everything to terminal
//
// Compile on Windows:
//   g++ -std=c++17 http_simple_clean.cpp -o http_simple_clean.exe -lws2_32
//
// Compile on Linux:
//   g++ -std=c++17 http_simple_clean.cpp -o http_simple_clean
//
// Run:
//   http_simple_clean.exe neverssl.com
// ═══════════════════════════════════════════════════════════════


// ── STEP 0: INCLUDES ────────────────────────────────────────────
// Windows and Linux use different socket libraries.
// We use #ifdef to include the right one depending on the OS.
// ── ⭐ INTERVIEW FOCUS: "Why different includes for Windows/Linux?"
//    Answer: Windows uses WinSock (winsock2.h), Linux has sockets
//    built into the OS kernel. Same concepts, different libraries.

#ifdef _WIN32
    #include <winsock2.h>   // Windows: core socket functions
    #include <ws2tcpip.h>   // Windows: getaddrinfo() for DNS
#else
    #include <sys/socket.h> // Linux: socket(), connect(), send(), recv()
    #include <netdb.h>      // Linux: getaddrinfo()
    #include <unistd.h>     // Linux: close()
    #include <arpa/inet.h>  // Linux: inet_ntop() (IP to string)
#endif

#include <iostream>  // cout, cerr
#include <string>    // std::string
#include <cstring>   // memset()

// Make Linux use same type names as Windows — cleaner cross-platform code
#ifndef _WIN32
    typedef int SOCKET;
    #define INVALID_SOCKET (-1)
    #define SOCKET_ERROR   (-1)
    #define closesocket(s) close(s)
#endif


int main(int argc, char* argv[]) {

    // Get host and path from command line
    // argc = number of arguments, argv = the argument strings
    std::string host = (argc >= 2) ? argv[1] : "neverssl.com";
    std::string path = (argc >= 3) ? argv[2] : "/";
    std::string port = "80"; // ⭐ INTERVIEW: Port 80 = standard HTTP port

    std::cout << "Fetching http://" << host << path << "\n\n";


    // ── STEP 1: WINSOCK INIT (Windows only) ─────────────────────
    // ⭐ INTERVIEW FOCUS: "What is WSAStartup?"
    //    Answer: Windows requires you to initialize the WinSock
    //    library before using ANY socket functions. Linux doesn't
    //    need this — sockets are always available in the kernel.
    //    MAKEWORD(2,2) = "I want WinSock version 2.2"

#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed!\n";
        return 1;
    }
#endif


    // ── STEP 2: DNS RESOLUTION ───────────────────────────────────
    // ⭐ INTERVIEW FOCUS: "How does your project find the IP?"
    //    Answer: getaddrinfo() does DNS lookup. It converts
    //    "neverssl.com" → "34.223.124.45". It checks local cache
    //    first, then asks the DNS server if not cached.
    //    We pass hints to say: "I want IPv4 (AF_INET) and TCP (SOCK_STREAM)"

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints)); // Zero out — avoid garbage values
    hints.ai_family   = AF_INET;      // IPv4 addresses only
    hints.ai_socktype = SOCK_STREAM;  // TCP (not UDP)

    struct addrinfo* dns_result = nullptr; // Will hold the resolved IP

    int dns_status = getaddrinfo(host.c_str(), port.c_str(), &hints, &dns_result);
    if (dns_status != 0) {
        std::cerr << "DNS failed: " << gai_strerror(dns_status) << "\n";
        return 1;
    }

    // Print the resolved IP (for learning purposes)
    char ip_str[INET_ADDRSTRLEN];
    struct sockaddr_in* ipv4 = (struct sockaddr_in*)dns_result->ai_addr;
    inet_ntop(AF_INET, &ipv4->sin_addr, ip_str, INET_ADDRSTRLEN);
    std::cout << "[DNS] " << host << " → " << ip_str << "\n";


    // ── STEP 3: CREATE SOCKET ────────────────────────────────────
    // ⭐ INTERVIEW FOCUS: "What is a socket?"
    //    Answer: A socket is a communication endpoint — like a phone.
    //    socket() creates it and returns a file descriptor (integer handle).
    //    We pass AF_INET (IPv4), SOCK_STREAM (TCP), 0 (auto protocol).
    //    At this point the socket exists but is NOT connected yet.

    SOCKET sock = socket(dns_result->ai_family,
                         dns_result->ai_socktype,
                         dns_result->ai_protocol);

    if (sock == INVALID_SOCKET) {
        freeaddrinfo(dns_result);
        std::cerr << "Socket creation failed!\n";
        return 1;
    }
    std::cout << "[SOCKET] Created (fd=" << sock << ")\n";


    // ── STEP 4: TCP CONNECT ──────────────────────────────────────
    // ⭐ INTERVIEW FOCUS: "What happens inside connect()?"
    //    Answer: connect() triggers the TCP 3-Way Handshake:
    //    Client → SYN      → Server  ("I want to connect")
    //    Client ← SYN-ACK  ← Server  ("OK, you ready?")
    //    Client → ACK      → Server  ("Yes, let's go!")
    //    The OS handles SYN/ACK/SYN-ACK automatically.
    //    When connect() returns successfully — connection is open.

    int conn = connect(sock, dns_result->ai_addr, (int)dns_result->ai_addrlen);
    freeaddrinfo(dns_result); // Free DNS result — no longer needed

    if (conn == SOCKET_ERROR) {
        closesocket(sock);
        std::cerr << "Connection failed!\n";
        return 1;
    }
    std::cout << "[TCP] Connected to " << host << ":" << port << "\n";


    // ── STEP 5: BUILD HTTP GET REQUEST ───────────────────────────
    // ⭐ INTERVIEW FOCUS: "What does your HTTP request look like?"
    //    Answer: HTTP/1.1 is a TEXT protocol. We build it as a string:
    //
    //    GET / HTTP/1.1\r\n        ← request line: method, path, version
    //    Host: neverssl.com\r\n    ← mandatory in HTTP/1.1 (virtual hosting)
    //    Connection: close\r\n     ← tells server to close after response
    //    \r\n                      ← BLANK LINE = end of headers (CRITICAL!)
    //
    // ⭐ INTERVIEW: "What is \r\n?"
    //    \r = carriage return, \n = newline. HTTP standard line ending.
    //    The final \r\n\r\n (blank line) tells server headers are done.
    //    Without it, server keeps waiting and never responds.

    std::string request = "";
    request += "GET " + path + " HTTP/1.1\r\n";
    request += "Host: " + host + "\r\n";
    request += "Connection: close\r\n";
    request += "\r\n"; // ← This blank line is CRITICAL

    std::cout << "\n[REQUEST]\n" << request;


    // ── STEP 6: SEND THE REQUEST ─────────────────────────────────
    // ⭐ INTERVIEW FOCUS: "How do you send data over a socket?"
    //    Answer: send() writes raw bytes to the socket.
    //    request.c_str() converts std::string to C-style char array.
    //    request.size() tells send() how many bytes to send.

    int sent = send(sock, request.c_str(), (int)request.size(), 0);
    if (sent == SOCKET_ERROR) {
        closesocket(sock);
        std::cerr << "Send failed!\n";
        return 1;
    }
    std::cout << "[HTTP] Sent " << sent << " bytes\n\n";


    // ── STEP 7: RECEIVE RESPONSE IN A LOOP ──────────────────────
    // ⭐ INTERVIEW FOCUS: "Why do you use a loop for recv()?"
    //    Answer: TCP is a stream protocol — data arrives in chunks
    //    of unpredictable size. One recv() call might get 500 bytes,
    //    the next might get 3000 bytes. We loop until recv() returns
    //    0 which means the server closed the connection.
    //    "Connection: close" in our request makes server close after
    //    sending — that's our signal that the response is complete.

    std::string full_response = "";
    char buffer[4096];     // 4KB temporary storage per chunk

    while (true) {
        int bytes = recv(sock, buffer, sizeof(buffer) - 1, 0);

        if (bytes < 0) {
            std::cerr << "Receive error!\n";
            break;
        }
        if (bytes == 0) {
            // Server closed connection = response is complete
            std::cout << "[TCP] Server closed connection\n";
            break;
        }

        buffer[bytes] = '\0';               // Null-terminate the chunk
        full_response.append(buffer, bytes); // Add chunk to full response
    }

    std::cout << "[HTTP] Received " << full_response.size() << " bytes\n\n";


    // ── STEP 8: PARSE — SPLIT HEADERS AND BODY ──────────────────
    // ⭐ INTERVIEW FOCUS: "How do you separate headers from body?"
    //    Answer: HTTP always uses \r\n\r\n as the separator.
    //    Everything BEFORE \r\n\r\n = headers
    //    Everything AFTER  \r\n\r\n = body (the HTML)
    //    We use find() to locate it, substr() to split.
    //    +4 in substr skips past the 4 characters of \r\n\r\n itself.

    std::string separator = "\r\n\r\n";
    size_t split = full_response.find(separator);

    if (split == std::string::npos) {
        std::cerr << "Could not find header/body separator!\n";
        closesocket(sock);
        return 1;
    }

    std::string headers = full_response.substr(0, split);
    std::string body    = full_response.substr(split + 4); // +4 skips \r\n\r\n

    // ⭐ INTERVIEW: "How do you get the status code?"
    //    The first line of headers is: "HTTP/1.1 200 OK"
    //    Position 9 onwards (skip "HTTP/1.1 ") = "200 OK"
    //    We read 3 characters to get "200"
    std::string status_line = headers.substr(0, headers.find("\r\n"));
    std::string status_code = status_line.substr(9, 3); // "200"

    std::cout << "[STATUS] " << status_line << "\n\n";
    std::cout << "[HEADERS]\n" << headers << "\n\n";
    std::cout << "[BODY] (first 500 chars)\n";
    std::cout << body.substr(0, 500) << "\n";


    // ── STEP 9: CLEANUP ──────────────────────────────────────────
    // ⭐ INTERVIEW FOCUS: "Why must you close the socket?"
    //    Answer: Sockets are OS resources (like file handles).
    //    If you don't close them, you leak resources.
    //    The OS has a limit on open sockets per process.
    //    Always close — even on error paths.

    closesocket(sock);
    std::cout << "\n[SOCKET] Closed\n";

#ifdef _WIN32
    WSACleanup(); // Windows: release WinSock resources
#endif

    return 0;
}
