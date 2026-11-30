// Tests for the portable HTTP client that the client and game server use to
// reach the website backend. A tiny listener on an ephemeral port stands in for
// the backend, so the tests check the real socket path rather than a mock.

#include "HttpClient.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    using SocketHandle = SOCKET;
    constexpr SocketHandle kInvalid = INVALID_SOCKET;
    #define TEST_CLOSE(s) closesocket(s)

namespace {
    // Winsock refuses socket(), bind() and listen() until WSAStartup has run.
    // The client does that lazily inside linear::http::request, but the stub
    // servers below create their listening socket before any request is made,
    // so the test has to initialise Winsock itself. A file-scope object is the
    // earliest point at which that can happen.
    struct WinsockInit {
        WinsockInit() {
            WSADATA data;
            WSAStartup(MAKEWORD(2, 2), &data);
        }
    } g_winsockInit;

    int failures = 0;

    void check(bool condition, const char* what) {
        if (condition) {
            std::printf("  ok   %s\n", what);
        } else {
            std::printf("  FAIL %s\n", what);
            ++failures;
        }
    }

    // A listener that answers each connection with a canned response and
    // records the request it received.
    class StubServer {
    public:
        StubServer(std::string response, int connections,
                   std::chrono::milliseconds delay = std::chrono::milliseconds(0))
            : response_(std::move(response)), remaining_(connections), delay_(delay) {}

        ~StubServer() { stop(); }

        bool start() {
            listening_ = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            if (listening_ == kInvalid) return false;

            int reuse = 1;
            setsockopt(listening_, SOL_SOCKET, SO_REUSEADDR,
                       reinterpret_cast<const char*>(&reuse), sizeof(reuse));

            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_port = 0;  // let the OS pick a free port
            address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

            if (bind(listening_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
                return false;
            }

            sockaddr_in bound{};
            int length = sizeof(bound);
            if (getsockname(listening_, reinterpret_cast<sockaddr*>(&bound), &length) != 0) {
                return false;
            }
            port_ = ntohs(bound.sin_port);

            if (listen(listening_, 4) != 0) {
                return false;
            }

            worker_ = std::thread([this] { serve(); });
            return true;
        }

        void stop() {
            if (!started_.exchange(true)) {
                if (worker_.joinable()) {
                    worker_.join();
                }
            }
        }

        uint16_t port() const { return port_; }
        const std::string& lastRequest() const { return lastRequest_; }

    private:
        void serve() {
            while (remaining_-- > 0) {
                const SocketHandle client = ::accept(listening_, nullptr, nullptr);
                if (client == kInvalid) {
                    break;
                }

                std::string request;
                char buffer[2048];
                while (request.find("\r\n\r\n") == std::string::npos) {
                    const auto received = ::recv(client, buffer, sizeof(buffer), 0);
                    if (received <= 0) break;
                    request.append(buffer, static_cast<size_t>(received));
                }

                // Read any request body the client announced.
                size_t bodyStart = request.find("\r\n\r\n");
                if (bodyStart != std::string::npos) {
                    bodyStart += 4;
                    size_t declared = 0;
                    const size_t lengthHeader = request.find("Content-Length:");
                    if (lengthHeader != std::string::npos) {
                        declared = static_cast<size_t>(std::atoi(request.c_str() + lengthHeader + 15));
                    }
                    while (request.size() - bodyStart < declared) {
                        const auto received = ::recv(client, buffer, sizeof(buffer), 0);
                        if (received <= 0) break;
                        request.append(buffer, static_cast<size_t>(received));
                    }
                }

                lastRequest_ = request;
                if (delay_.count() > 0) {
                    std::this_thread::sleep_for(delay_);
                }
                ::send(client, response_.data(), static_cast<int>(response_.size()), 0);
                TEST_CLOSE(client);
            }
        }

        std::string response_;
        int remaining_ = 1;
        SocketHandle listening_ = kInvalid;
        uint16_t port_ = 0;
        std::thread worker_;
        std::atomic<bool> started_{false};
        std::chrono::milliseconds delay_;
        std::string lastRequest_;
    };

    std::string baseUrl(const StubServer& server) {
        return "http://127.0.0.1:" + std::to_string(server.port());
    }

    // A gzip stream around `data`, built from uncompressed deflate blocks so the
    // test does not stand on the reader it is checking. The trailer's CRC-32 is
    // left zero because inflateGzip checks the length beside it, not the CRC
    // (see GitZlib.h); the length is real, because that is checked.
    std::string gzipStream(const std::string& data) {
        std::string out;
        out.push_back('\x1f');
        out.push_back('\x8b');
        out.push_back(8);     // deflate
        out.push_back(0);     // no flags: no name, comment, extra field or header CRC
        for (int byte = 0; byte < 4; ++byte) out.push_back(0);  // modification time
        out.push_back(0);     // maximum compression hint
        out.push_back(0xFF);  // unknown operating system

        std::size_t cursor = 0;
        do {
            const std::size_t chunk = std::min<std::size_t>(65535, data.size() - cursor);
            const bool last = cursor + chunk >= data.size();
            const unsigned length = static_cast<unsigned>(chunk);
            out.push_back(static_cast<char>(last ? 1 : 0));
            out.push_back(static_cast<char>(length & 0xFF));
            out.push_back(static_cast<char>((length >> 8) & 0xFF));
            out.push_back(static_cast<char>((~length) & 0xFF));
            out.push_back(static_cast<char>(((~length) >> 8) & 0xFF));
            out.append(data, cursor, chunk);
            cursor += chunk;
        } while (cursor < data.size());

        for (int byte = 0; byte < 4; ++byte) out.push_back(0);  // CRC-32, not checked
        const std::uint32_t size = static_cast<std::uint32_t>(data.size());
        for (int byte = 0; byte < 4; ++byte) {
            out.push_back(static_cast<char>((size >> (byte * 8)) & 0xFFu));
        }
        return out;
    }
}

int main() {
    std::printf("HTTP client tests\n");

    {
        // The declared length matches the body exactly: the client trims to it,
        // so a mismatch here would truncate the assertion below.
        StubServer server("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n"
                          "Content-Length: 22\r\nConnection: close\r\n\r\n{\"success\":true,\"n\":1}",
                          1);
        check(server.start(), "stub server listens on an ephemeral port");

        const linear::http::Response response = linear::http::request("GET", baseUrl(server) + "/api/games");
        check(response.ok(), "GET returns a 2xx status");
        check(response.status == 200, "status code is parsed from the status line");
        check(response.body == "{\"success\":true,\"n\":1}", "body is read in full");
        check(!response.networkError(), "a completed request is not a network error");
        check(response.headers.find("Content-Type: application/json") != std::string::npos,
              "the response headers are handed to the caller");

        const std::string request = server.lastRequest();
        check(request.compare(0, 4, "GET ") == 0, "request line uses the given method");
        check(request.find("GET /api/games HTTP/1.1") != std::string::npos, "path is sent verbatim");
        check(request.find("Host: 127.0.0.1") != std::string::npos, "Host header carries the port");
        check(request.find("Connection: close") != std::string::npos, "client asks the server to close");
        check(request.find("Accept-Encoding: gzip\r\n") != std::string::npos,
              "the client asks for a compressed body");

        server.stop();
    }

    {
        StubServer server("HTTP/1.1 201 Created\r\nContent-Length: 2\r\n\r\n{}", 1);
        check(server.start(), "second stub server listens");

        const linear::http::Response response =
            linear::http::request("POST", baseUrl(server) + "/api/login", "{\"username\":\"a\"}", "token-123");
        check(response.status == 201, "non-200 success codes are reported as they arrived");
        check(response.ok(), "201 counts as success");

        const std::string request = server.lastRequest();
        check(request.compare(0, 5, "POST ") == 0, "POST method is sent");
        check(request.find("Authorization: Bearer token-123") != std::string::npos, "bearer token is sent");
        check(request.find("Content-Type: application/json") != std::string::npos, "JSON content type is set");
        check(request.find("Content-Length: 16") != std::string::npos, "body length is declared");
        check(request.size() >= 18 && request.substr(request.size() - 16) == "{\"username\":\"a\"}",
              "body follows the headers");

        server.stop();
    }

    {
        StubServer server("HTTP/1.1 404 Not Found\r\nContent-Length: 2\r\n\r\n{}", 1);
        check(server.start(), "third stub server listens");

        const linear::http::Response response = linear::http::request("GET", baseUrl(server) + "/missing");
        check(response.status == 404, "error status is reported");
        check(!response.ok(), "404 is not a success");

        server.stop();
    }

    {
        // The progress callback is what moves the updater's bar: it has to see
        // the body arrive and know how large the server said it would be.
        StubServer server("HTTP/1.1 200 OK\r\nContent-Length: 22\r\nConnection: close\r\n\r\n"
                          "{\"success\":true,\"n\":1}",
                          1);
        check(server.start(), "progress stub server listens");

        long long lastReceived = -1;
        long long lastTotal = -1;
        int calls = 0;
        const linear::http::Response response = linear::http::request(
            "GET", baseUrl(server) + "/api/games", "", "", 5000,
            [&](long long received, long long total) {
                ++calls;
                lastReceived = received;
                lastTotal = total;
            });
        check(response.ok(), "a request with a progress callback succeeds");
        check(calls > 0, "progress is reported while the body arrives");
        check(lastTotal == 22, "the declared length reaches the callback");
        check(lastReceived == 22, "the last report covers the whole body");

        server.stop();
    }

    {
        // A Cancel button has to reach a request in flight: a server that sits on
        // its answer must not hold the caller for the read timeout.
        StubServer server("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n{}", 1,
                          std::chrono::milliseconds(1500));
        check(server.start(), "slow stub server listens");

        const auto began = std::chrono::steady_clock::now();
        const linear::http::Response response = linear::http::request(
            "GET", baseUrl(server) + "/slow", "", "", 30000, linear::http::ProgressCallback(),
            [&began]() {
                return std::chrono::steady_clock::now() - began > std::chrono::milliseconds(200);
            });
        const auto took = std::chrono::steady_clock::now() - began;

        check(response.networkError(), "a cancelled request is a network error");
        check(response.error == "cancelled", "a cancelled request says it was cancelled");
        check(took < std::chrono::milliseconds(1000), "cancelling does not wait for the timeout");

        server.stop();
    }

    {
        // The browser fetches pages, not the backend's JSON, so it asks for HTML.
        StubServer server("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n{}", 1);
        check(server.start(), "accept stub server listens");

        const linear::http::Response response = linear::http::request(
            "GET", baseUrl(server) + "/page", "", "", 5000, linear::http::ProgressCallback(),
            linear::http::CancelCheck(), "text/html");
        check(response.ok(), "a request with its own Accept header succeeds");
        check(server.lastRequest().find("Accept: text/html\r\n") != std::string::npos,
              "the caller's Accept header is the one sent");

        server.stop();
    }

    {
        // https is spoken through SChannel, so it gets as far as connecting: a
        // port with nothing on it fails as a connection rather than as a scheme
        // this client refuses.
        const linear::http::Response response =
            linear::http::request("GET", "https://127.0.0.1:1/");
        check(response.networkError(), "an https URL that cannot connect is a network error");
        check(response.error.find("Could not connect") != std::string::npos,
              "https is attempted instead of being refused for want of TLS");
    }

    {
        // Real servers answer a generated page in chunks; the sizes are framing,
        // not page text, so they must not reach the reader.
        StubServer server("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
                          "7\r\n{\"a\":1}\r\n0\r\n\r\n",
                          1);
        check(server.start(), "chunked stub server listens");

        const linear::http::Response response =
            linear::http::request("GET", baseUrl(server) + "/chunked");
        check(response.ok(), "a chunked response is a success");
        check(response.body == "{\"a\":1}", "chunk sizes are framing, not body bytes");

        server.stop();
    }

    {
        // What a server sends back when it honours Accept-Encoding: gzip. The
        // Content-Length is the compressed size, because that is what crossed
        // the wire; the caller must still receive the original bytes.
        const std::string json = "{\"success\":true,\"games\":[{\"id\":7,\"title\":\"Sky\"}]}";
        const std::string compressed = gzipStream(json);
        StubServer server("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n"
                          "Content-Encoding: gzip\r\nContent-Length: " +
                              std::to_string(compressed.size()) +
                              "\r\nConnection: close\r\n\r\n" + compressed,
                          1);
        check(server.start(), "gzip stub server listens");

        const linear::http::Response response =
            linear::http::request("GET", baseUrl(server) + "/api/games");
        check(response.ok(), "a gzip response is a success");
        check(response.body == json,
              "a gzip body arrives inflated to the bytes the server compressed");
        check(response.error.empty(), "inflating a good body reports no error");

        server.stop();
    }

    {
        // A gzip body that stops before its trailer is what a dropped
        // connection leaves behind: it must fail, not hand over a prefix.
        const std::string json = "{\"success\":true}";
        std::string compressed = gzipStream(json);
        compressed.resize(compressed.size() - 4);
        StubServer server("HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\nContent-Length: " +
                              std::to_string(compressed.size()) + "\r\n\r\n" + compressed,
                          1);
        check(server.start(), "truncated gzip stub server listens");

        const linear::http::Response response =
            linear::http::request("GET", baseUrl(server) + "/api/games");
        check(!response.error.empty(), "a gzip body cut short reports an error");
        check(response.body.empty(), "a gzip body cut short yields no body");

        server.stop();
    }

    {
        // Nothing could decode this, so the caller gets it back byte for byte
        // rather than a body silently run through a decoder for something else.
        const std::string encoded("\xce\xb1\xce\xb2\xce\xb3", 6);
        StubServer server("HTTP/1.1 200 OK\r\nContent-Encoding: br\r\nContent-Length: " +
                              std::to_string(encoded.size()) + "\r\n\r\n" + encoded,
                          1);
        check(server.start(), "unreadable-encoding stub server listens");

        const linear::http::Response response =
            linear::http::request("GET", baseUrl(server) + "/page");
        check(response.ok(), "a body in an encoding the client does not read is still a response");
        check(response.body == encoded, "such a body is passed through untouched");

        server.stop();
    }

    {
        // Port 1 on loopback: nothing listens there, so the connect must fail
        // rather than hang.
        const auto started = std::chrono::steady_clock::now();
        const linear::http::Response response =
            linear::http::request("GET", "http://127.0.0.1:1/", "", "", 1000);
        const auto elapsed = std::chrono::steady_clock::now() - started;

        check(response.networkError(), "an unreachable server is a network error");
        check(!response.error.empty(), "an unreachable server explains itself");
        check(elapsed < std::chrono::seconds(5), "a failed connect returns promptly");
    }

    if (failures == 0) {
        std::printf("All HTTP client checks passed.\n");
        return 0;
    }
    std::printf("%d HTTP client check(s) failed.\n", failures);
    return 1;
}
