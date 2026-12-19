#ifndef SOCKET_UTILS_H
#define SOCKET_UTILS_H

#include <cstddef>

bool send_all(int fd, const char* buffer, std::size_t length);
int create_server_socket(int port);

#endif
