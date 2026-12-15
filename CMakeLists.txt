cmake_minimum_required(VERSION 3.16)

project(ReverseProxy LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Create utility library
add_library(socket_utils STATIC
    src/socket_utils.cpp
)

# Specify header directory
target_include_directories(socket_utils PUBLIC include)

# Server executable
add_executable(reverse_proxy src/main.cpp)

# Client executable
add_executable(tcp_client src/client.cpp)

# Link utility library to both executables
target_link_libraries(reverse_proxy PRIVATE socket_utils)
target_link_libraries(tcp_client PRIVATE socket_utils)
