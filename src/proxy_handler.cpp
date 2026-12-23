#include "proxy_handler.h"
#include "socket_utils.h"
#include "http_parser.h"
#include "http_response.h"

#include <iostream>
#include <string>
#include <cerrno>
#include <cstdio>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <optional>
#include <charconv>
#include <algorithm>
#include <unordered_set>
#include <sstream>
#include <cctype>
#include <system_error>
#include "backend.h"


//responsible only for receiving the HTTP request and checking its size and boundaries.
enum class ReceiveResult {
    Success,
    Disconnected,
    Error
};

static ReceiveResult receive_http_request(
    int client_fd,
    std::string& request
) {

    char buffer[1024];

    while (request.find("\r\n\r\n") == std::string::npos) {

        ssize_t bytes_received = recv(
            client_fd,
            buffer,
            sizeof(buffer),
            0
        );

        if (bytes_received < 0) {

            if (errno == EINTR)
                continue;

            perror("Receive failed");
            return ReceiveResult::Error;
        }

        if (bytes_received == 0) {

            std::cout << "Client disconnected\n";

            return ReceiveResult::Disconnected;
        }

        request.append(buffer, bytes_received);

        if (request.size() > 8192) {

            send_http_error(
                client_fd,
                431,
                "Request Header Fields Too Large"
            );

            return ReceiveResult::Error;
        }
    }

    size_t header_end = request.find("\r\n\r\n");

    if (request.size() != header_end + 4) {

        send_http_error(client_fd, 400, "Bad Request");

        return ReceiveResult::Error;
    }

    return ReceiveResult::Success;
}

//check whether the request is supported.

struct HttpError {

    int status_code;
    const char* reason;
};

static bool get_content_length(
    const HttpResponse& response,
    std::optional<size_t>& content_length
) {

    content_length.reset();

    for (const auto& header : response.headers) {

        if (header.first != "content-length")
            continue;

        // Reject duplicate Content-Length headers
        if (content_length.has_value())
            return false;

        size_t value = 0;

        const char* begin = header.second.data();
        const char* end = begin + header.second.size();

        auto result = std::from_chars(begin, end, value);

        if (result.ec != std::errc{} ||
            result.ptr != end) {

            return false;
        }

        content_length = value;
    }

    return true;
}

static HttpError validate_http_request(
    const HttpRequest& request
) {

    if (request.method != "GET") {
        return {405, "Method Not Allowed"};
    }

    if (request.version != "HTTP/1.1" &&
        request.version != "HTTP/1.0") {

        return {505, "HTTP Version Not Supported"};
    }

    auto host = request.headers.find("host");

    if (request.version == "HTTP/1.1" &&
        (host == request.headers.end() ||
         host->second.empty())) {

        return {400, "Bad Request"};
    }

    auto length = request.headers.find("content-length");

    if (request.headers.count("transfer-encoding") ||
        (length != request.headers.end() &&
         length->second != "0")) {

        return {400, "Bad Request"};
    }

    return {0, ""};
}

//Connect to backend

static int connect_to_backend(
    int client_fd,
    int port
) {

    int backend_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (backend_fd == -1) {

        perror("Backend socket creation failed");

        send_http_error(
            client_fd,
            500,
            "Internal Server Error"
        );

        return -1;
    }

    sockaddr_in backend_addr{};

    backend_addr.sin_family = AF_INET;
    backend_addr.sin_port = htons(port);
    backend_addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (connect(backend_fd,
                (sockaddr*)&backend_addr,
                sizeof(backend_addr)) == -1) {

        perror("Backend connection failed");

        send_http_error(client_fd, 502, "Bad Gateway");

        close(backend_fd);

        return -1;
    }

    return backend_fd;
}


static bool receive_response_headers(
    int backend_fd,
    std::string& response
) {

    char buffer[1024];

    while (true) {

        size_t header_end = response.find("\r\n\r\n");

        if (header_end != std::string::npos) {
            return header_end + 4 <= 8192;
        }

        if (response.size() >= 8192)
            return false;

        ssize_t bytes_received = recv(
            backend_fd,
            buffer,
            sizeof(buffer),
            0
        );

        if (bytes_received < 0) {

            if (errno == EINTR)
                continue;

            perror("Failed to receive response headers");

            return false;
        }

        if (bytes_received == 0)
            return false;

        response.append(buffer, bytes_received);
    }
}

static bool build_response_headers(
    const HttpResponse& response,
    std::string& output
) {

    std::unordered_set<std::string> headers_to_remove = {
        "connection",
        "keep-alive",
        "proxy-connection",
        "transfer-encoding",
        "te",
        "trailer",
        "upgrade",
        "proxy-authenticate",
        "proxy-authorization"
    };

    // Find additional connection-specific headers
    for (const auto& header : response.headers) {

        if (header.first != "connection")
            continue;

        std::istringstream stream(header.second);
        std::string token;

        while (std::getline(stream, token, ',')) {

            size_t start = token.find_first_not_of(" \t");
            size_t end = token.find_last_not_of(" \t");

            if (start == std::string::npos)
                continue;

            token = token.substr(start, end - start + 1);

            std::transform(
                token.begin(),
                token.end(),
                token.begin(),
                [](unsigned char c) {
                    return std::tolower(c);
                }
            );

            headers_to_remove.insert(token);
        }
    }

    // Do not allow Connection to remove body framing
    if (headers_to_remove.count("content-length"))
        return false;

    // Construct status line
    output = response.version + " "
           + std::to_string(response.status_code) + " "
           + response.reason + "\r\n";

    // Preserve remaining response headers
    for (const auto& header : response.headers) {

        if (headers_to_remove.count(header.first))
            continue;

        output += header.first + ": "
                + header.second + "\r\n";
    }

    output += "Connection: close\r\n";
    output += "\r\n";

    return true;
}

//backend response receiving and forwarding loop

static bool forward_response(
    int backend_fd,
    int client_fd
) {

    std::string raw_response;

    // 1. Receive complete HTTP response headers
    if (!receive_response_headers(backend_fd, raw_response)) {

        send_http_error(client_fd, 502, "Bad Gateway");

        return false;
    }

    // 2. Parse response headers
    HttpResponse response;

    if (!parse_http_response(raw_response, response)) {

        send_http_error(client_fd, 502, "Bad Gateway");

        return false;
    }

    // 3. Reject unsupported transfer encodings
    for (const auto& header : response.headers) {

        if (header.first == "transfer-encoding") {

            send_http_error(client_fd, 502, "Bad Gateway");

            return false;
        }
    }

    // 4. Reject unsupported informational responses
    if (response.status_code >= 100 &&
        response.status_code < 200) {

        send_http_error(client_fd, 502, "Bad Gateway");

        return false;
    }

    // 5. Extract Content-Length
    std::optional<size_t> content_length;

    if (!get_content_length(response, content_length)) {

        send_http_error(client_fd, 502, "Bad Gateway");

        return false;
    }

    // 204 responses must not contain Content-Length
    if (response.status_code == 204 &&
        content_length.has_value()) {

        send_http_error(client_fd, 502, "Bad Gateway");

        return false;
    }

    // 205 responses must not contain content
    if (response.status_code == 205 &&
        content_length.has_value() &&
        *content_length != 0) {

        send_http_error(client_fd, 502, "Bad Gateway");

        return false;
    }

    // 6. Determine whether a body is expected
    bool no_body =
        response.status_code == 204 ||
        response.status_code == 205 ||
        response.status_code == 304;

    std::optional<size_t> remaining = content_length;

    if (no_body)
        remaining = 0;

    // 7. Identify body bytes already received
    size_t initial_body_size =
        raw_response.size() - response.header_bytes;

    if (remaining.has_value() &&
        initial_body_size > *remaining) {

        send_http_error(client_fd, 502, "Bad Gateway");

        return false;
    }

    // 8. Reconstruct response headers
    std::string forwarded_headers;

    if (!build_response_headers(response, forwarded_headers)) {

        send_http_error(client_fd, 502, "Bad Gateway");

        return false;
    }

    // 9. Send response headers to client
    if (!send_all(client_fd,
                  forwarded_headers.data(),
                  forwarded_headers.size())) {

        return false;
    }

    // 10. Forward body bytes already received
    if (initial_body_size > 0) {

        if (!send_all(
                client_fd,
                raw_response.data() + response.header_bytes,
                initial_body_size)) {

            return false;
        }

        if (remaining.has_value())
            *remaining -= initial_body_size;
    }

    // 11. Stream the remaining body
    char buffer[1024];

    while (!remaining.has_value() || *remaining > 0) {

        size_t bytes_to_read = sizeof(buffer);

        if (remaining.has_value()) {

            bytes_to_read =
                std::min(sizeof(buffer), *remaining);
        }

        ssize_t bytes_received = recv(
            backend_fd,
            buffer,
            bytes_to_read,
            0
        );

        if (bytes_received < 0) {

            if (errno == EINTR)
                continue;

            perror("Error receiving response body");

            return false;
        }

        if (bytes_received == 0) {

            // Backend closed before expected body arrived
            if (remaining.has_value() && *remaining > 0) {

                std::cerr << "Incomplete response body\n";

                return false;
            }

            return true;
        }

        if (!send_all(client_fd, buffer, bytes_received)) {

            std::cerr << "Failed to forward response body\n";

            return false;
        }

        if (remaining.has_value())
            *remaining -= bytes_received;
    }

    return true;
}

//request-handling pipeline.

int handle_client(int client_fd) {

    // 1. Receive HTTP request
    std::string request;

    ReceiveResult result =
        receive_http_request(client_fd, request);

    if (result == ReceiveResult::Disconnected)
        return 0;

    if (result == ReceiveResult::Error)
        return 1;

    // 2. Parse request
    HttpRequest parsed_request;

    if (!parse_http_request(request, parsed_request)) {

        send_http_error(client_fd, 400, "Bad Request");

        return 1;
    }

    // 3. Validate request
    HttpError error = validate_http_request(parsed_request);

    if (error.status_code != 0) {

        send_http_error(
            client_fd,
            error.status_code,
            error.reason
        );

        return 1;
    }

    // Log request
    std::cout << "Method: " << parsed_request.method << "\n";
    std::cout << "Path: " << parsed_request.path << "\n";
    std::cout << "Version: " << parsed_request.version << "\n";

    // 4. Connect to backend
    const BackendServer& backend = select_backend();

    std::cout << "Selected: " << backend.name
            << " | Port: " << backend.port << "\n";

    int backend_fd = connect_to_backend(
        client_fd,
        backend.port
    );

    if (backend_fd == -1)
        return 1;

    if (backend_fd == -1)
        return 1;

    int status = 0;

    // 5. Forward HTTP request
    if (!send_all(backend_fd,
                  request.data(),
                  request.size())) {

        std::cerr << "Failed to forward HTTP request\n";

        send_http_error(client_fd, 502, "Bad Gateway");

        status = 1;

    } else {

        // 6. Receive and forward backend response
        if (!forward_response(backend_fd, client_fd)) {
            status = 1;
        }
    }

    if (status == 0) {
        std::cout << "Request handled by "
                << backend.name << "\n";
    }

    // 7. Close backend connection
    close(backend_fd);

    return status;
}

