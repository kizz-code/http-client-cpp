// ─────────────────────────────────────────────────────────────────────────────
// main.cpp — Entry Point
//
// This file handles:
//   1. Parsing command-line arguments (host, path, port)
//   2. Creating an HttpClient object
//   3. Making the GET request
//   4. Displaying results
//
// Usage:
//   ./http_client example.com
//   ./http_client example.com /about
//   ./http_client example.com / 80
// ─────────────────────────────────────────────────────────────────────────────

#include "http_client.h"
#include <iostream>
#include <string>

// ─────────────────────────────────────────────────────────────────────────────
// Helper: Parse URL into host, path, port
//
// Input:  "example.com/about/us"
// Output: host="example.com", path="/about/us", port="80"
//
// Input:  "http://example.com/page"
// Output: host="example.com", path="/page", port="80"
// ─────────────────────────────────────────────────────────────────────────────
void parseUrl(const std::string& url,
              std::string& host,
              std::string& path,
              std::string& port) {

    std::string working = url;

    // Remove "http://" prefix if present (we don't support HTTPS in this client)
    if (working.substr(0, 7) == "http://") {
        working = working.substr(7);  // Remove first 7 characters
    }

    // Find where the path starts (the first "/" after the host)
    size_t slash_pos = working.find('/');

    if (slash_pos == std::string::npos) {
        // No slash found — the entire URL is the host
        host = working;
        path = "/";  // Default to root path
    } else {
        host = working.substr(0, slash_pos);   // Everything before the /
        path = working.substr(slash_pos);       // Everything from / onwards
    }

    // Check if host contains a port number (e.g., "example.com:8080")
    size_t colon_pos = host.find(':');
    if (colon_pos != std::string::npos) {
        port = host.substr(colon_pos + 1);  // Extract the port
        host = host.substr(0, colon_pos);   // Remove port from host
    } else {
        port = "80";  // Default HTTP port
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// printUsage() — Show how to use the program
// ─────────────────────────────────────────────────────────────────────────────
void printUsage(const char* program_name) {
    std::cout << "\nUsage:\n";
    std::cout << "  " << program_name << " <host> [path] [port]\n\n";
    std::cout << "Examples:\n";
    std::cout << "  " << program_name << " example.com\n";
    std::cout << "  " << program_name << " example.com /\n";
    std::cout << "  " << program_name << " httpbin.org /get\n";
    std::cout << "  " << program_name << " neverssl.com / 80\n";
    std::cout << "  " << program_name << " example.com/about\n\n";
    std::cout << "Note: HTTPS (port 443) requires TLS — use HTTP (port 80) sites only.\n";
    std::cout << "      Try: example.com, httpbin.org, neverssl.com\n\n";
}


// ─────────────────────────────────────────────────────────────────────────────
// main() — The program starts here
//
// argc = argument count (how many command-line arguments were given)
// argv = argument vector (array of C-strings with the actual arguments)
//
// argv[0] = the program name itself (e.g., "./http_client")
// argv[1] = first argument (the host or URL)
// argv[2] = second argument (the path, optional)
// argv[3] = third argument (the port, optional)
// ─────────────────────────────────────────────────────────────────────────────

int main(int argc, char* argv[]) {

    std::cout << "═══════════════════════════════════════════════\n";
    std::cout << "   Simple HTTP Client — Built with Raw Sockets\n";
    std::cout << "   No libcurl, No HTTP library — Pure C++\n";
    std::cout << "═══════════════════════════════════════════════\n";

    // ── Determine host, path, port ─────────────────────────────────────────

    std::string host, path, port;

    if (argc < 2) {
        // No arguments given — use a default for demo purposes
        std::cout << "\nNo host specified. Running demo with example.com...\n";
        host = "example.com";
        path = "/";
        port = "80";
    } else {
        // argv[1] might be "example.com" or "example.com/path" or "http://example.com"
        parseUrl(std::string(argv[1]), host, path, port);

        // Allow overriding path and port from separate arguments
        if (argc >= 3) path = std::string(argv[2]);
        if (argc >= 4) port = std::string(argv[3]);
    }

    // ── Create HttpClient and make the request ─────────────────────────────

    try {
        // Create our HTTP client object
        // The constructor initializes WinSock on Windows
        HttpClient client;

        // Make the GET request — this is the one function that does everything:
        //   DNS → TCP connect → send request → receive → parse
        HttpResponse response = client.get(host, path, port);

        // Display the complete response
        client.printResponse(response, true);

        // ── Show Interview-Ready Summary ───────────────────────────────────
        if (response.success) {
            std::cout << "\n╔══════════════════════════════════════════╗\n";
            std::cout << "║  Technical Summary (For Interviews!)     ║\n";
            std::cout << "╚══════════════════════════════════════════╝\n";
            std::cout << "1. DNS:     getaddrinfo() resolved hostname to IP\n";
            std::cout << "2. TCP:     socket() + connect() established connection\n";
            std::cout << "3. HTTP:    Manually constructed GET request with \\r\\n\\r\\n\n";
            std::cout << "4. RECV:    recv() loop collected response in chunks\n";
            std::cout << "5. PARSE:   Split at \\r\\n\\r\\n for headers/body\n";
            std::cout << "6. STATUS:  Handled code " << response.status_code << "\n";
            std::cout << "7. CLEAN:   closesocket() released resources\n";
        }

        // Return 0 for success, 1 for failure (standard Unix convention)
        return response.success ? 0 : 1;

    } catch (const std::exception& e) {
        // This catches errors like "WSAStartup failed" (Windows WinSock init error)
        std::cerr << "[FATAL] " << e.what() << std::endl;
        printUsage(argv[0]);
        return 1;
    }
}
