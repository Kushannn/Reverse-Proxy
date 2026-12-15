#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <string>
#include <cerrno>
#include <cstdio>
#include "socket_utils.h"

int main() {

    // 1. Create a TCP socket
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd == -1) {
        perror("Socket creation failed");
        return 1;
    }

    // Allow reuse of the server address
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR,
               &opt, sizeof(opt));

    // 2. Configure the server address
    sockaddr_in server_addr{};

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(8080);
    server_addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    // 3. Bind the socket to the address
    if (bind(server_fd, (sockaddr*)&server_addr,
             sizeof(server_addr)) == -1) {
        perror("Bind failed");
        close(server_fd);
        return 1;
    }

    // 4. Start listening for connections
    if (listen(server_fd, 5) == -1) {
        perror("Listen failed");
        close(server_fd);
        return 1;
    }

    std::cout << "Server listening on port 8080\n";

    // 5. Accept a client connection
    sockaddr_in client_addr{};
    socklen_t client_len = sizeof(client_addr);

    int client_fd = accept(server_fd,
                           (sockaddr*)&client_addr,
                           &client_len);

    if (client_fd == -1) {
        perror("Accept failed");
        close(server_fd);
        return 1;
    }

    std::cout << "Client connected\n";

    
    std::string request;
    char buffer[1024];

    //  Receive HTTP request headers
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
            close(client_fd);
            close(server_fd);
            return 1;
        }

        if (bytes_received == 0) {
            std::cout << "Client disconnected\n";
            close(client_fd);
            close(server_fd);
            return 0;
        }

        request.append(buffer, bytes_received);

        // Prevent unlimited header accumulation
        if (request.size() > 8192) {
            std::cerr << "Request too large\n";
            close(client_fd);
            close(server_fd);
            return 1;
        }
    }

    // Print the received HTTP request
    std::cout << "HTTP Request:\n";
    std::cout << request << "\n";

    //  Create the HTTP response body
    std::string body =
        "<html>"
        "<head><title>My Server</title></head>"
        "<body>"
        "<h1>My C++ HTTP Server</h1>"
        "<p>Built using raw TCP sockets.</p>"
        "</body>"
        "</html>";
    //  Construct the complete HTTP response
    std::string response =
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/html\r\n"
        "Content-Length: " + std::to_string(body.size()) + "\r\n"
        "Connection: close\r\n"
        "\r\n" +
        body;

    //  Send the complete response
    if (!send_all(client_fd,
                response.data(),
                response.size())) {

        std::cerr << "Failed to send HTTP response\n";
        close(client_fd);
        close(server_fd);
        return 1;
    }

    std::cout << "HTTP response sent\n";


    //  Close both sockets
    close(client_fd);
    close(server_fd);

    std::cout << "Server closed\n";

    return 0;
}
