#include "socket_utils.h"

#include <sys/socket.h>
#include <cerrno>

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
