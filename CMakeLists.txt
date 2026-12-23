cmake_minimum_required(VERSION 3.16)

project(ReverseProxy LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(socket_utils STATIC
    src/socket_utils.cpp
)

target_include_directories(socket_utils PUBLIC include)

add_executable(reverse_proxy
    src/main.cpp
    src/http_parser.cpp
    src/http_response.cpp
    src/proxy_handler.cpp
    src/backend.cpp
)

add_executable(tcp_client src/client.cpp)

target_link_libraries(reverse_proxy PRIVATE socket_utils)
target_link_libraries(tcp_client PRIVATE socket_utils)
