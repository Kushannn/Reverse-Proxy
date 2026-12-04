cmake_minimum_required(VERSION 3.16)
project(reverse_proxy LANGUAGES CXX)

set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)
add_executable(reverse_proxy src/main.cpp)
target_compile_features(reverse_proxy PRIVATE cxx_std_17)
target_compile_options(reverse_proxy PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(reverse_proxy PRIVATE Threads::Threads)
