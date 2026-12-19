#include <iostream>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <cstdio>

#include "socket_utils.h"
#include "proxy_handler.h"

int main() {

    int server_fd = create_server_socket(8080);

    if (server_fd == -1)
        return 1;

    std::cout << "Server listening on port 8080\n";

    int client_fd;

    do {
        client_fd = accept(server_fd, nullptr, nullptr);
    } while (client_fd == -1 && errno == EINTR);

    if (client_fd == -1) {

        perror("Accept failed");
        close(server_fd);

        return 1;
    }

    std::cout << "Client connected\n";

    int status = handle_client(client_fd);

    close(client_fd);
    close(server_fd);

    std::cout << "Server closed\n";

    return status;
}
