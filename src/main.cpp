#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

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

    // 6. Receive and send messages
    char buffer[1024];

    while (true) {

        ssize_t bytes_received = recv(client_fd,
                                      buffer,
                                      sizeof(buffer),
                                      0);

        if (bytes_received == 0) {
            std::cout << "Client disconnected\n";
            break;
        }

        if (bytes_received < 0) {
            perror("Receive failed");
            break;
        }

        std::cout << "Client: ";
        std::cout.write(buffer, bytes_received);
        std::cout << std::flush;

        // Echo the received data back to the client
        ssize_t total_sent = 0;

        while (total_sent < bytes_received) {
            ssize_t bytes_sent = send(
                client_fd,
                buffer + total_sent,
                bytes_received - total_sent,
                MSG_NOSIGNAL
            );

            if (bytes_sent <= 0) {
                break;
            }

            total_sent += bytes_sent;
        }

        if (total_sent != bytes_received) {
            std::cerr << "Send failed\n";
            break;
        }
    }

    // 7. Close both sockets
    close(client_fd);
    close(server_fd);

    std::cout << "Server closed\n";

    return 0;
}
