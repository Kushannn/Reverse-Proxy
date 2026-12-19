#include "http_response.h"
#include "socket_utils.h"

bool send_http_error(
    int client_fd,
    int status_code,
    const std::string& reason
) {

    std::string body =
        std::to_string(status_code) + " " + reason + "\n";

    std::string response =
        "HTTP/1.1 " + std::to_string(status_code)
        + " " + reason + "\r\n";

    response += "Content-Type: text/plain\r\n";

    response += "Content-Length: "
                + std::to_string(body.size()) + "\r\n";

    response += "Connection: close\r\n";

    if (status_code == 405) {
        response += "Allow: GET\r\n";
    }

    response += "\r\n";
    response += body;

    return send_all(
        client_fd,
        response.data(),
        response.size()
    );
}
