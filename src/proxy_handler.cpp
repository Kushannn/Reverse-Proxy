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

//backend response receiving and forwarding loop

static bool forward_response(
    int backend_fd,
    int client_fd
) {

    char buffer[1024];

    bool response_started = false;

    while (true) {

        ssize_t bytes_received = recv(
            backend_fd,
            buffer,
            sizeof(buffer),
            0
        );

        if (bytes_received == 0) {

            if (!response_started) {

                send_http_error(
                    client_fd, 502, "Bad Gateway"
                );

                return false;
            }

            return true;
        }

        if (bytes_received < 0) {

            if (errno == EINTR)
                continue;

            perror("Error receiving backend response");

            if (!response_started) {

                send_http_error(
                    client_fd, 502, "Bad Gateway"
                );
            }

            return false;
        }

        response_started = true;

        if (!send_all(client_fd,
                      buffer,
                      bytes_received)) {

            std::cerr
                << "Failed to forward backend response\n";

            return false;
        }
    }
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
    int backend_fd = connect_to_backend(client_fd, 9000);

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

    // 7. Close backend connection
    close(backend_fd);

    return status;
}
