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


static bool valid_header_name(const std::string& name) {

    if (name.empty())
        return false;

    const std::string special = "!#$%&'*+-.^_`|~";

    for (unsigned char c : name) {

        bool alphanumeric =
            (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9');

        if (!alphanumeric &&
            special.find(c) == std::string::npos) {

            return false;
        }
    }

    return true;
}

static bool valid_header_value(const std::string& value) {

    for (unsigned char c : value) {

        if ((c < 32 && c != '\t') || c == 127)
            return false;
    }

    return true;
}


bool parse_http_response(
    const std::string& raw_response,
    HttpResponse& parsed_response
) {

    parsed_response = HttpResponse{};

    // 1. Find the end of response headers
    size_t header_end = raw_response.find("\r\n\r\n");

    if (header_end == std::string::npos)
        return false;

    parsed_response.header_bytes = header_end + 4;

    // 2. Extract the status line
    size_t line_end = raw_response.find("\r\n");

    std::string status_line =
        raw_response.substr(0, line_end);

    // 3. Find the separators in the status line
    size_t first_space = status_line.find(' ');

    if (first_space == std::string::npos)
        return false;

    size_t second_space =
        status_line.find(' ', first_space + 1);

    if (second_space == std::string::npos)
        return false;

    // 4. Extract HTTP version
    parsed_response.version =
        status_line.substr(0, first_space);

    if (parsed_response.version != "HTTP/1.0" &&
        parsed_response.version != "HTTP/1.1") {

        return false;
    }

    // 5. Extract status code
    std::string code = status_line.substr(
        first_space + 1,
        second_space - first_space - 1
    );

    if (code.size() != 3 ||
        code.find_first_not_of("0123456789")
            != std::string::npos) {

        return false;
    }

    parsed_response.status_code = std::stoi(code);

    if (parsed_response.status_code < 100 ||
        parsed_response.status_code > 599) {

        return false;
    }

    // 6. Extract reason phrase
    parsed_response.reason =
        status_line.substr(second_space + 1);

    if (!valid_header_value(parsed_response.reason))
        return false;

    // 7. Parse individual response headers
    size_t position = line_end + 2;

    while (position < header_end) {

        size_t next_line_end =
            raw_response.find("\r\n", position);

        if (next_line_end == std::string::npos ||
            next_line_end > header_end) {

            return false;
        }

        std::string line = raw_response.substr(
            position,
            next_line_end - position
        );

        size_t colon_pos = line.find(':');

        if (colon_pos == std::string::npos)
            return false;

        std::string key = line.substr(0, colon_pos);
        std::string value = line.substr(colon_pos + 1);

        if (!valid_header_name(key) ||
            !valid_header_value(value)) {

            return false;
        }

        value = trim(value);

        // Convert header name to lowercase
        std::transform(
            key.begin(),
            key.end(),
            key.begin(),
            [](unsigned char c) {
                return std::tolower(c);
            }
        );

        parsed_response.headers.emplace_back(key, value);

        position = next_line_end + 2;
    }

    return true;
}
