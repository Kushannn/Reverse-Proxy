#include "socket_utils.h"

#include <sys/socket.h>
#include <cerrno>
#include <netinet/in.h>
#include <unistd.h>
#include <cstdio>

bool send_all(int fd, const char* buffer, std::size_t length) {

    std::size_t total_sent = 0;

    while (total_sent < length) {

        ssize_t bytes_sent = send(
            fd,
            buffer + total_sent,
            length - total_sent,
            MSG_NOSIGNAL
        );

        if (bytes_sent < 0) {

            if (errno == EINTR)
                continue;

            return false;
        }

        if (bytes_sent == 0)
            return false;

        total_sent += bytes_sent;
    }

    return true;
}

int create_server_socket(int port) {

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd == -1) {
        perror("Socket creation failed");
        return -1;
    }

    int opt = 1;

    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR,
                   &opt, sizeof(opt)) == -1) {

        perror("setsockopt failed");
        close(server_fd);
        return -1;
    }

    sockaddr_in server_addr{};

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    server_addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (bind(server_fd,
             (sockaddr*)&server_addr,
             sizeof(server_addr)) == -1) {

        perror("Bind failed");
        close(server_fd);
        return -1;
    }

    if (listen(server_fd, 5) == -1) {

        perror("Listen failed");
        close(server_fd);
        return -1;
    }

    return server_fd;
}
