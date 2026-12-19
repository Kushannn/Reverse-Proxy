#include "http_parser.h"

#include <sstream>
#include <algorithm>
#include <cctype>

// Remove leading and trailing spaces and tabs
std::string trim(const std::string& str) {

    size_t start = str.find_first_not_of(" \t");
    size_t end = str.find_last_not_of(" \t");

    if (start == std::string::npos)
        return "";

    return str.substr(start, end - start + 1);
}

bool parse_http_request(
    const std::string& raw_request,
    HttpRequest& parsed_request
) {

    parsed_request = HttpRequest{};

    // 1. Check that the HTTP headers are complete
    if (raw_request.find("\r\n\r\n") == std::string::npos)
        return false;

    std::istringstream stream(raw_request);
    std::string line;

    // 2. Read the request line
    if (!std::getline(stream, line))
        return false;

    if (!line.empty() && line.back() == '\r')
        line.pop_back();

    // 3. Parse method, path and version
    std::istringstream request_line(line);

    if (!(request_line >> parsed_request.method
                       >> parsed_request.path
                       >> parsed_request.version)) {
        return false;
    }

    // Reject unexpected extra fields
    std::string extra;

    if (request_line >> extra)
        return false;

    // 4. Parse HTTP headers
    while (std::getline(stream, line)) {

        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        // Empty line means end of headers
        if (line.empty())
            return true;

        size_t colon_pos = line.find(':');

        if (colon_pos == std::string::npos ||
            colon_pos == 0)
            return false;

        std::string key = line.substr(0, colon_pos);

        std::string value = trim(
            line.substr(colon_pos + 1)
        );

        // Convert header name to lowercase
        std::transform(
            key.begin(),
            key.end(),
            key.begin(),
            [](unsigned char c) {
                return std::tolower(c);
            }
        );

        // Reject duplicate headers in this basic version
        if (parsed_request.headers.count(key))
            return false;

        parsed_request.headers[key] = value;
    }

    return false;
}
