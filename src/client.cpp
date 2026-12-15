#include <iostream>
#include <cstdio>
#include <string>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

int main() {

    // 1. Create a TCP socket
    int client_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (client_fd == -1) {
        perror("Socket creation failed");
        return 1;
    }

    // 2. Configure the server address
    sockaddr_in server_addr{};

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(8080);

    inet_pton(AF_INET, "127.0.0.1",
              &server_addr.sin_addr);

    // 3. Connect to the server
    if (connect(client_fd,
                (sockaddr*)&server_addr,
                sizeof(server_addr)) == -1) {

        perror("Connection failed");
        close(client_fd);
        return 1;
    }

    std::cout << "Connected to server\n";

    std::string message;
    char buffer[1024];

    while (true) {

        std::cout << "Enter message: ";

        if (!std::getline(std::cin, message))
            break;

        if (message == "exit")
            break;

        if (message.empty())
            continue;

        // 4. Send the complete message
        size_t total_sent = 0;

        while (total_sent < message.size()) {

            ssize_t bytes_sent = send(
                client_fd,
                message.data() + total_sent,
                message.size() - total_sent,
                MSG_NOSIGNAL
            );

            if (bytes_sent <= 0) {
                perror("Send failed");
                close(client_fd);
                return 1;
            }

            total_sent += bytes_sent;
        }

        // 5. Receive the complete echoed message
        size_t total_received = 0;

        std::cout << "Server: ";

        while (total_received < message.size()) {

            size_t remaining = message.size() - total_received;

            ssize_t bytes_received = recv(
                client_fd,
                buffer,
                remaining < sizeof(buffer)
                    ? remaining : sizeof(buffer),
                0
            );

            if (bytes_received <= 0) {

                if (bytes_received == 0)
                    std::cout << "Server disconnected\n";
                else
                    perror("Receive failed");

                close(client_fd);
                return 1;
            }

            std::cout.write(buffer, bytes_received);

            total_received += bytes_received;
        }

        std::cout << "\n";
    }

    // 6. Close the socket
    close(client_fd);

    std::cout << "Client disconnected\n";

    return 0;
}
