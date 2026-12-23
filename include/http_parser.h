#ifndef HTTP_PARSER_H
#define HTTP_PARSER_H

#include <string>
#include <unordered_map>
#include <vector>
#include <utility>
#include <cstddef>

struct HttpRequest {
    std::string method;
    std::string path;
    std::string version;

    std::unordered_map<std::string, std::string> headers;
};

struct HttpResponse {
    std::string version;
    int status_code = 0;
    std::string reason;

    std::size_t header_bytes = 0;

    std::vector<std::pair<std::string, std::string>> headers;
};

bool parse_http_request(
    const std::string& raw_request,
    HttpRequest& parsed_request
);

bool parse_http_response(
    const std::string& raw_response,
    HttpResponse& parsed_response
);

#endif
