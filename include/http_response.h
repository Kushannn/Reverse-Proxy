#ifndef HTTP_RESPONSE_H
#define HTTP_RESPONSE_H

#include <string>

bool send_http_error(
    int client_fd,
    int status_code,
    const std::string& reason
);

#endif
