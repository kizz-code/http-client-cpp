// ─────────────────────────────────────────────────────────────────────────────
// http_client.cpp — The engine room of our HTTP client
//
// WHAT HAPPENS WHEN YOU VISIT A WEBSITE (simplified):
//   1. Your browser looks up the IP address of "example.com"  → DNS Resolution
//   2. Your browser opens a TCP connection to that IP on port 80 → Socket Connect
//   3. Your browser sends a formatted text request → HTTP Request
//   4. The server sends back a formatted text response → HTTP Response
//   5. Your browser separates headers from HTML → Parsing
//
// We're doing ALL of this manually with raw sockets!
// ─────────────────────────────────────────────────────────────────────────────

#include "http_client.h"  // Our own header — brings in the class definition

#include <iostream>    // std::cout, std::cerr — for printing to terminal
#include <sstream>     // std::stringstream — lets us build strings piece by piece
#include <stdexcept>   // std::runtime_error — for throwing exceptions on errors
#include <cstring>     // memset() — fills memory with zeros (used to clear structs)
#include <algorithm>   // std::transform — we use it to convert strings to lowercase

// ─────────────────────────────────────────────────────────────────────────────
// On Linux/Mac, the socket "handle" is called a file descriptor (int).
// On Windows, it's called SOCKET (which is actually a typedef for uintptr_t).
// We define SOCKET for Linux so our code can use the same type name on both.
// ─────────────────────────────────────────────────────────────────────────────
#ifndef _WIN32
    typedef int SOCKET;              // On Linux, sockets are just integers
    #define INVALID_SOCKET (-1)      // An invalid socket has value -1
    #define SOCKET_ERROR   (-1)      // Most socket functions return -1 on error
    #define closesocket(s) close(s)  // Windows calls it closesocket(); Linux calls it close()
#endif


// ═════════════════════════════════════════════════════════════════════════════
// CONSTRUCTOR — Called when we write: HttpClient client;
// Its job: initialize WinSock on Windows (Linux doesn't need this)
// ═════════════════════════════════════════════════════════════════════════════

HttpClient::HttpClient() : winsock_initialized(false) {
    // The ": winsock_initialized(false)" part is a "member initializer list"
    // It sets winsock_initialized = false BEFORE the constructor body runs
    // This is the preferred C++ way to initialize member variables

#ifdef _WIN32
    // Windows requires you to "start up" the WinSock library before using it
    // WSAData is a struct that receives version/capability info about WinSock
    WSADATA wsaData;

    // WSAStartup() initializes WinSock
    // MAKEWORD(2, 2) means "we want WinSock version 2.2"
    // &wsaData is where WinSock writes its info
    // Returns 0 on success, non-zero on failure
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);

    if (result != 0) {
        // Throw an exception — the program cannot continue without sockets
        throw std::runtime_error("WSAStartup failed with error: " + std::to_string(result));
    }

    winsock_initialized = true;  // Mark that we need to clean up later
#endif
}


// ═════════════════════════════════════════════════════════════════════════════
// DESTRUCTOR — Called automatically when the HttpClient object is destroyed
// Its job: clean up WinSock on Windows to prevent resource leaks
// ═════════════════════════════════════════════════════════════════════════════

HttpClient::~HttpClient() {
#ifdef _WIN32
    if (winsock_initialized) {
        WSACleanup();  // Tell Windows: "we're done with WinSock, free resources"
    }
#endif
}


// ═════════════════════════════════════════════════════════════════════════════
// connectToServer() — Step 1: DNS Resolution + TCP Connection
//
// Think of this like dialing a phone number:
//   - getaddrinfo() = looking up someone's number in a phonebook
//   - socket()      = picking up the phone
//   - connect()     = dialing and waiting for them to answer
// ═════════════════════════════════════════════════════════════════════════════

int HttpClient::connectToServer(const std::string& host, const std::string& port) {

    // ── Step 1A: Set up "hints" for getaddrinfo() ──────────────────────────
    // addrinfo is a struct that describes what kind of address we want
    struct addrinfo hints;

    // memset fills the entire hints struct with zeros
    // This is important — uninitialized structs can have garbage values
    // &hints = pointer to the struct, 0 = fill with zeros, sizeof(hints) = how many bytes
    memset(&hints, 0, sizeof(hints));

    hints.ai_family   = AF_INET;      // AF_INET = IPv4. Use AF_UNSPEC for both IPv4+IPv6
    hints.ai_socktype = SOCK_STREAM;  // SOCK_STREAM = TCP (reliable, ordered connection)
                                      // (vs SOCK_DGRAM which is UDP — unreliable but fast)

    // ── Step 1B: DNS Resolution via getaddrinfo() ──────────────────────────
    // getaddrinfo() is a modern, IPv6-compatible DNS resolver
    // It converts "example.com" + "80" into actual IP address structures

    struct addrinfo* result = nullptr;  // Will point to a linked list of results
                                        // (a domain can have multiple IP addresses!)

    // getaddrinfo parameters:
    //   host.c_str()  = "example.com" (c_str() converts std::string to C-style char*)
    //   port.c_str()  = "80"
    //   &hints        = our preferences (IPv4, TCP)
    //   &result       = where to store the results
    int status = getaddrinfo(host.c_str(), port.c_str(), &hints, &result);

    if (status != 0) {
        // gai_strerror() converts the error code to a human-readable message
        throw std::runtime_error("DNS resolution failed for '" + host + "': " +
                                 gai_strerror(status));
    }

    // ── Step 1C: Print the resolved IP (for educational visibility) ────────
    // result is a linked list — we'll use the first address found
    // The actual IP is stored in ai_addr, but it's in binary network format
    // We need inet_ntop() to convert it to "93.184.216.34" style string
    if (result) {
        char ip_str[INET_ADDRSTRLEN];  // INET_ADDRSTRLEN = 16 (enough for "255.255.255.255\0")

        // Cast the generic sockaddr* to sockaddr_in* to access IPv4 fields
        struct sockaddr_in* ipv4 = (struct sockaddr_in*)result->ai_addr;

        // inet_ntop: "internet address to presentation"
        // AF_INET = IPv4, &ipv4->sin_addr = the binary IP, ip_str = output buffer
        inet_ntop(AF_INET, &ipv4->sin_addr, ip_str, INET_ADDRSTRLEN);

        std::cout << "[DNS] Resolved " << host << " → " << ip_str << std::endl;
    }

    // ── Step 1D: Create a Socket ───────────────────────────────────────────
    // A socket is like a telephone — it's the communication endpoint
    // socket() creates it and returns a "file descriptor" (an integer handle)

    // Parameters come from the first result getaddrinfo() gave us:
    //   ai_family   = AF_INET (IPv4)
    //   ai_socktype = SOCK_STREAM (TCP)
    //   ai_protocol = 0 (auto-detect, usually IPPROTO_TCP)
    SOCKET sockfd = socket(result->ai_family,
                           result->ai_socktype,
                           result->ai_protocol);

    if (sockfd == INVALID_SOCKET) {
        freeaddrinfo(result);  // IMPORTANT: always free getaddrinfo() results!
        throw std::runtime_error("Failed to create socket");
    }

    std::cout << "[SOCKET] Created socket (fd=" << sockfd << ")" << std::endl;

    // ── Step 1E: Connect to the Server ────────────────────────────────────
    // connect() does the TCP 3-way handshake:
    //   Client → SYN →         Server   ("I want to connect")
    //   Client ← SYN-ACK ←    Server   ("OK, acknowledged")
    //   Client → ACK →         Server   ("Great, let's talk")
    // After this, the TCP connection is established

    // connect() parameters:
    //   sockfd      = our socket
    //   ai_addr     = server's address (IP + port in binary format)
    //   ai_addrlen  = size of that address structure
    int conn_result = connect(sockfd, result->ai_addr, (int)result->ai_addrlen);

    // Free the addrinfo linked list — we no longer need it after connecting
    freeaddrinfo(result);

    if (conn_result == SOCKET_ERROR) {
        closesocket(sockfd);  // Close the socket before throwing
        throw std::runtime_error("Failed to connect to " + host + ":" + port);
    }

    std::cout << "[TCP] Connected to " << host << ":" << port << std::endl;

    // Return the socket file descriptor — caller will use this to send/receive
    return (int)sockfd;
}


// ═════════════════════════════════════════════════════════════════════════════
// buildRequest() — Step 2: Construct the HTTP GET Request String
//
// HTTP is a TEXT protocol. A GET request looks EXACTLY like this:
//
//   GET /index.html HTTP/1.1\r\n
//   Host: example.com\r\n
//   Connection: close\r\n
//   \r\n
//
// Rules:
//   - Each header line ends with \r\n (carriage return + newline)
//   - The request ends with a BLANK LINE (\r\n alone) — this signals "I'm done"
//   - "Connection: close" tells the server to close the connection after responding
//     (simplifies our code — otherwise we'd need to keep track of persistent connections)
// ═════════════════════════════════════════════════════════════════════════════

std::string HttpClient::buildRequest(const std::string& host, const std::string& path) {

    // std::stringstream is like a string builder — we append to it piece by piece
    std::stringstream request;

    // ── Request Line ───────────────────────────────────────────────────────
    // FORMAT: METHOD SPACE PATH SPACE HTTP-VERSION CRLF
    // GET    = we want to GET (retrieve) a resource
    // path   = which resource (e.g., "/" for homepage, "/about" for about page)
    // HTTP/1.1 = protocol version (1.1 supports keep-alive, host header required)
    request << "GET " << path << " HTTP/1.1\r\n";

    // ── Headers ───────────────────────────────────────────────────────────
    // "Host" header is MANDATORY in HTTP/1.1
    // Needed because one server can host multiple websites (virtual hosting)
    // The server uses this to know which site you want
    request << "Host: " << host << "\r\n";

    // Tell the server to close the connection after sending the response
    // Without this, HTTP/1.1 keeps connections alive (persistent connections)
    // We don't want that complexity — we just want one request/response
    request << "Connection: close\r\n";

    // Identify ourselves (polite practice — some servers block requests without User-Agent)
    request << "User-Agent: SimpleCppHttpClient/1.0\r\n";

    // Tell the server what response formats we can handle
    // */* means "anything" — we'll accept HTML, JSON, whatever
    request << "Accept: */*\r\n";

    // ── Empty Line = End of Headers ────────────────────────────────────────
    // This \r\n is CRITICAL — it tells the server "headers are done, process my request"
    // Without this, the server will wait forever for more headers
    request << "\r\n";

    return request.str();  // .str() converts stringstream to std::string
}


// ═════════════════════════════════════════════════════════════════════════════
// sendAndReceive() — Step 3: Send the request, receive the full response
//
// Sending is simple — one call to send()
// Receiving is trickier — we must loop because:
//   - TCP is a STREAM protocol — data can arrive in chunks of any size
//   - We don't know the total response size in advance
//   - We keep receiving until the server closes the connection (recv returns 0)
// ═════════════════════════════════════════════════════════════════════════════

std::string HttpClient::sendAndReceive(int sockfd, const std::string& request) {

    // ── Step 3A: Send the HTTP Request ────────────────────────────────────
    // send() writes data to the socket (sends it over the network)
    // Parameters:
    //   sockfd       = our connected socket
    //   request.c_str() = the HTTP request string as a C-style char array
    //   request.size()  = how many bytes to send
    //   0            = flags (0 = no special behavior)

    int bytes_sent = send(sockfd,
                          request.c_str(),
                          (int)request.size(),
                          0);

    if (bytes_sent == SOCKET_ERROR) {
        throw std::runtime_error("Failed to send HTTP request");
    }

    std::cout << "[HTTP] Sent " << bytes_sent << " bytes" << std::endl;

    // Print the request we sent (for educational purposes)
    std::cout << "\n[REQUEST SENT]\n";
    std::cout << "─────────────────────────────────────\n";
    std::cout << request;
    std::cout << "─────────────────────────────────────\n\n";

    // ── Step 3B: Receive the Response in a Loop ────────────────────────────
    // The response might be thousands of bytes — it comes in chunks
    // We accumulate all chunks into one string

    std::string full_response;  // We'll build the complete response here

    // Buffer = temporary storage for each chunk of data we receive
    // 4096 bytes = 4KB per chunk — a reasonable size
    const int BUFFER_SIZE = 4096;
    char buffer[BUFFER_SIZE];

    int total_bytes = 0;

    // Keep receiving until recv() returns 0 (server closed connection)
    // or returns -1 (error)
    while (true) {
        // recv() reads available data from the socket into our buffer
        // Parameters:
        //   sockfd      = our socket
        //   buffer      = where to store the received bytes
        //   BUFFER_SIZE = max bytes to read in this call
        //   0           = flags (0 = normal behavior)
        // Returns:
        //   > 0  = number of bytes actually received
        //   = 0  = server closed the connection (we're done!)
        //   < 0  = error occurred
        int bytes_received = recv(sockfd, buffer, BUFFER_SIZE - 1, 0);

        if (bytes_received < 0) {
            // An error occurred during receive
            throw std::runtime_error("Error receiving data from server");
        }

        if (bytes_received == 0) {
            // Server closed the connection — this is our signal that
            // the response is complete. This is why "Connection: close" matters!
            std::cout << "[TCP] Server closed connection. Transfer complete." << std::endl;
            break;  // Exit the while loop
        }

        // Null-terminate the buffer so we can treat it as a C string
        // (buffer might not be null-terminated — we must add it ourselves)
        buffer[bytes_received] = '\0';

        // Append this chunk to our full response string
        // We use append() with the byte count instead of string concatenation
        // because the body might contain binary data (images, etc.)
        full_response.append(buffer, bytes_received);

        total_bytes += bytes_received;
    }

    std::cout << "[HTTP] Received " << total_bytes << " bytes total" << std::endl;

    return full_response;
}


// ═════════════════════════════════════════════════════════════════════════════
// parseResponse() — Step 4: Parse the Raw HTTP Response
//
// A raw HTTP response looks like this:
//
//   HTTP/1.1 200 OK\r\n
//   Content-Type: text/html\r\n
//   Content-Length: 648\r\n
//   Server: ECS (dcb/7F5B)\r\n
//   \r\n
//   <!doctype html>
//   <html>...
//
// We need to:
//   1. Find the \r\n\r\n that separates headers from body
//   2. Parse the first line (status line) for the status code
//   3. Parse each header line into key: value pairs
//   4. Store the rest as the body
// ═════════════════════════════════════════════════════════════════════════════

HttpResponse HttpClient::parseResponse(const std::string& raw) {

    HttpResponse response;
    response.raw_response = raw;  // Store the original for reference
    response.success = false;     // Assume failure until we confirm success

    if (raw.empty()) {
        response.error_message = "Empty response from server";
        return response;
    }

    // ── Step 4A: Split Headers and Body at \r\n\r\n ───────────────────────
    // The separator between headers and body is ALWAYS "\r\n\r\n"
    // (blank line in the HTTP response)

    const std::string HEADER_BODY_SEPARATOR = "\r\n\r\n";

    // find() searches for the separator and returns its position
    // If not found, returns std::string::npos (a special "not found" value)
    size_t separator_pos = raw.find(HEADER_BODY_SEPARATOR);

    if (separator_pos == std::string::npos) {
        response.error_message = "Invalid HTTP response: no header/body separator found";
        return response;
    }

    // Extract everything BEFORE the separator = headers section
    std::string headers_section = raw.substr(0, separator_pos);

    // Extract everything AFTER the separator = body
    // separator_pos + 4 skips past the 4 characters of \r\n\r\n
    response.body = raw.substr(separator_pos + 4);

    // ── Step 4B: Parse the Status Line (first line of headers) ───────────
    // Status line format: "HTTP/1.1 200 OK"
    // We need to extract: 200 and "OK"

    // Find the end of the first line
    size_t first_line_end = headers_section.find("\r\n");
    std::string status_line = headers_section.substr(0, first_line_end);

    std::cout << "[PARSE] Status line: " << status_line << std::endl;

    // Use stringstream to split the status line by spaces
    std::stringstream ss(status_line);
    std::string http_version;   // "HTTP/1.1"
    std::string status_code_str; // "200"

    ss >> http_version;      // Read up to first space → "HTTP/1.1"
    ss >> status_code_str;   // Read up to next space → "200"

    // std::stoi() = "string to integer" — converts "200" to the integer 200
    try {
        response.status_code = std::stoi(status_code_str);
    } catch (...) {
        // stoi throws if the string isn't a valid integer
        response.error_message = "Could not parse status code from: " + status_line;
        return response;
    }

    // getline() reads the remainder of the stream as the status message
    // ss still has " OK" in it — getline reads until newline
    std::getline(ss, response.status_message);

    // Remove leading space (the space between "200" and "OK")
    if (!response.status_message.empty() && response.status_message[0] == ' ') {
        response.status_message = response.status_message.substr(1);
    }

    // ── Step 4C: Parse Individual Header Lines ─────────────────────────────
    // Each header is on its own line: "Content-Type: text/html; charset=UTF-8"
    // We split by \r\n and process each line

    // Skip the first line (status line) — start from first_line_end + 2
    std::string remaining_headers = headers_section.substr(first_line_end + 2);

    // Use stringstream to iterate line by line
    std::stringstream header_stream(remaining_headers);
    std::string line;

    while (std::getline(header_stream, line)) {
        // std::getline uses '\n' by default — remove the leftover '\r'
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();  // Remove last character ('\r')
        }

        if (line.empty()) continue;  // Skip empty lines

        // Find the colon that separates header name from value
        // "Content-Type: text/html"
        //              ^
        size_t colon_pos = line.find(':');
        if (colon_pos == std::string::npos) continue;  // Skip malformed headers

        // Extract header name and value
        std::string key   = line.substr(0, colon_pos);
        std::string value = line.substr(colon_pos + 1);  // Everything after ":"

        // Remove leading space from value ": text/html" → "text/html"
        if (!value.empty() && value[0] == ' ') {
            value = value.substr(1);
        }

        // Convert key to lowercase for case-insensitive lookup later
        // HTTP headers are case-insensitive: "Content-Type" == "content-type"
        std::transform(key.begin(), key.end(), key.begin(), ::tolower);

        response.headers[key] = value;  // Store in our map
    }

    response.success = true;  // Parsing succeeded
    return response;
}


// ═════════════════════════════════════════════════════════════════════════════
// get() — The Public Interface: Orchestrates All Steps
//
// This is what you call from main(). It chains together all the private methods:
//   connect → build request → send & receive → parse → return
// ═════════════════════════════════════════════════════════════════════════════

HttpResponse HttpClient::get(const std::string& host,
                             const std::string& path,
                             const std::string& port) {

    HttpResponse response;
    response.success = false;

    int sockfd = -1;

    try {
        std::cout << "\n╔══════════════════════════════════════════╗\n";
        std::cout << "║  HTTP GET Request                        ║\n";
        std::cout << "╚══════════════════════════════════════════╝\n";
        std::cout << "Host: " << host << "  Path: " << path
                  << "  Port: " << port << "\n\n";

        // ── Step 1: Connect ────────────────────────────────────────────────
        sockfd = connectToServer(host, port);

        // ── Step 2: Build the HTTP request string ──────────────────────────
        std::string request = buildRequest(host, path);

        // ── Step 3: Send request and collect response ──────────────────────
        std::string raw_response = sendAndReceive(sockfd, request);

        // ── Step 4: Parse the response into structured data ────────────────
        response = parseResponse(raw_response);

        // ── Step 5: Handle specific status codes ───────────────────────────
        switch (response.status_code) {
            case 200:
                std::cout << "\n[STATUS] 200 OK — Request successful!\n";
                break;

            case 301:
            case 302: {
                // Redirect — the resource has moved to a new URL
                // The new location is in the "Location" header
                std::string location = "unknown";
                if (response.headers.count("location")) {  // .count() checks if key exists
                    location = response.headers["location"];
                }
                std::cout << "\n[STATUS] " << response.status_code
                          << " Redirect → " << location << "\n";
                std::cout << "[INFO] To follow redirects, make a new request to: "
                          << location << "\n";
                break;
            }

            case 404:
                std::cout << "\n[STATUS] 404 Not Found — The page doesn't exist\n";
                break;

            case 403:
                std::cout << "\n[STATUS] 403 Forbidden — Server denied access\n";
                break;

            case 500:
                std::cout << "\n[STATUS] 500 Internal Server Error — Server-side problem\n";
                break;

            default:
                std::cout << "\n[STATUS] " << response.status_code
                          << " " << response.status_message << "\n";
        }

    } catch (const std::exception& e) {
        // Catch any exception thrown by our helper methods
        response.success = false;
        response.error_message = e.what();  // .what() returns the error message string
        std::cerr << "[ERROR] " << e.what() << std::endl;
    }

    // ── Cleanup: Always close the socket ──────────────────────────────────
    // We MUST close the socket regardless of success or failure
    // Otherwise we leak a system resource (file descriptors are limited)
    if (sockfd != -1) {
        closesocket(sockfd);
        std::cout << "[SOCKET] Connection closed\n";
    }

    return response;
}


// ═════════════════════════════════════════════════════════════════════════════
// printResponse() — Display the response in a readable format
// ═════════════════════════════════════════════════════════════════════════════

void HttpClient::printResponse(const HttpResponse& response, bool show_body) {

    if (!response.success) {
        std::cerr << "\n[FAILED] " << response.error_message << std::endl;
        return;
    }

    std::cout << "\n╔══════════════════════════════════════════╗\n";
    std::cout << "║  HTTP Response Summary                   ║\n";
    std::cout << "╚══════════════════════════════════════════╝\n";
    std::cout << "Status: " << response.status_code
              << " " << response.status_message << "\n";
    std::cout << "Headers: " << response.headers.size() << " received\n";
    std::cout << "Body size: " << response.body.size() << " bytes\n";

    // Print all headers
    std::cout << "\n[RESPONSE HEADERS]\n";
    std::cout << "──────────────────────────────────────────\n";
    for (const auto& header : response.headers) {
        // auto& header is a std::pair<string, string>
        // .first = header name, .second = header value
        std::cout << header.first << ": " << header.second << "\n";
    }

    if (show_body && !response.body.empty()) {
        std::cout << "\n[RESPONSE BODY] (first 2000 chars)\n";
        std::cout << "──────────────────────────────────────────\n";

        // Only print first 2000 characters — HTML can be very long
        size_t print_length = std::min(response.body.size(), (size_t)2000);
        std::cout << response.body.substr(0, print_length);

        if (response.body.size() > 2000) {
            std::cout << "\n\n... [" << (response.body.size() - 2000)
                      << " more bytes not shown] ...\n";
        }
    }

    std::cout << "\n──────────────────────────────────────────\n";
}


// ═════════════════════════════════════════════════════════════════════════════
// printHeaders() — Print only the headers
// ═════════════════════════════════════════════════════════════════════════════

void HttpClient::printHeaders(const HttpResponse& response) {
    printResponse(response, false);  // Call printResponse with show_body = false
}
