#ifndef HTTP_CLIENT_H   // "Include guard" — prevents this file from being
#define HTTP_CLIENT_H   // included twice if multiple files reference it

// ─────────────────────────────────────────────────────────────────────────────
// STANDARD LIBRARY INCLUDES
// These are headers that come built-in with C++
// ─────────────────────────────────────────────────────────────────────────────

#include <string>   // For std::string — we use strings everywhere (URLs, responses)
#include <map>      // For std::map — we'll store HTTP headers as key→value pairs

// ─────────────────────────────────────────────────────────────────────────────
// PLATFORM-SPECIFIC SOCKET INCLUDES
// Windows and Linux use DIFFERENT socket libraries — we handle both here
// ─────────────────────────────────────────────────────────────────────────────

#ifdef _WIN32
    // _WIN32 is automatically defined when compiling on Windows
    #include <winsock2.h>   // Core Windows socket functions (connect, send, recv)
    #include <ws2tcpip.h>   // Adds getaddrinfo() — modern DNS resolution function
    #pragma comment(lib, "ws2_32.lib")  // Tell the linker: "also link winsock library"
#else
    // On Linux/Mac, sockets are built into the OS — no special library needed
    #include <sys/socket.h>  // socket(), connect(), send(), recv()
    #include <netdb.h>       // getaddrinfo() — resolves hostnames to IP addresses
    #include <unistd.h>      // close() — closes a socket file descriptor
    #include <arpa/inet.h>   // inet_ntop() — converts binary IP to human-readable string
#endif

// ─────────────────────────────────────────────────────────────────────────────
// HttpResponse STRUCT
// A "struct" is a simple container that groups related data together.
// After we receive data from the server, we parse it into this structure.
// ─────────────────────────────────────────────────────────────────────────────

struct HttpResponse {
    int status_code;                    // e.g., 200 (OK), 301 (Redirect), 404 (Not Found)
    std::string status_message;         // e.g., "OK", "Moved Permanently", "Not Found"
    std::map<std::string, std::string> headers;  // All response headers (Host, Content-Type, etc.)
    std::string body;                   // The actual HTML/content after the headers
    std::string raw_response;           // The entire unmodified response from server
    bool success;                       // Did the request complete without errors?
    std::string error_message;          // If something went wrong, the error description
};

// ─────────────────────────────────────────────────────────────────────────────
// HttpClient CLASS
// A "class" bundles data + functions together.
// This class handles: DNS → TCP connection → Send request → Receive response → Parse
// ─────────────────────────────────────────────────────────────────────────────

class HttpClient {
public:
    // ── Constructor & Destructor ───────────────────────────────────────────
    HttpClient();   // Called when we create: HttpClient client;
    ~HttpClient();  // Called automatically when the object goes out of scope — cleans up

    // ── Main Public Method ─────────────────────────────────────────────────
    // This is the one function you call from main() — it does everything
    // host    = "example.com"
    // path    = "/index.html" (default is "/" for homepage)
    // port    = "80" (default HTTP port)
    HttpResponse get(const std::string& host,
                     const std::string& path = "/",
                     const std::string& port = "80");

    // ── Display Helpers ────────────────────────────────────────────────────
    void printResponse(const HttpResponse& response, bool show_body = true);
    void printHeaders(const HttpResponse& response);

private:
    // ── Private Helper Methods ─────────────────────────────────────────────
    // These are internal steps — the outside world doesn't call these directly

    // Step 1: Create a socket and connect it to the server
    // Returns the socket "file descriptor" (an integer handle), or -1 on error
    int connectToServer(const std::string& host, const std::string& port);

    // Step 2: Build the HTTP GET request string
    // e.g., "GET / HTTP/1.1\r\nHost: example.com\r\n\r\n"
    std::string buildRequest(const std::string& host, const std::string& path);

    // Step 3: Send the request and receive the full response
    std::string sendAndReceive(int sockfd, const std::string& request);

    // Step 4: Parse raw response text into our HttpResponse struct
    HttpResponse parseResponse(const std::string& raw);

    // ── Private Data Members ───────────────────────────────────────────────
    bool winsock_initialized;  // Windows only: tracks if WinSock was started up
};

#endif // HTTP_CLIENT_H  — closes the include guard we opened at the top
