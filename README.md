# Multithreaded reverse proxy

## Day 1 — environment and repository

- [ ] Sketch the request and response paths for both kinds of proxy. A forward proxy acts for a client contacting an origin server. A reverse proxy accepts requests for a service and forwards them to a backend. In each sketch, mark who chooses the destination.
- [ ] Open the project folder in Arch or in Ubuntu under WSL. Run `git status`. If you extracted the source ZIP into a new folder, run `git init -b main` there first.
- [ ] Check the compiler and tools. The project uses C++17, POSIX sockets and the standard library. The planned toolkit includes Git, CMake, Make, GDB, strace, Python 3, curl, Wireshark, wrk and compiler support for AddressSanitizer and ThreadSanitizer.
- [ ] Build and run the starter with the commands below.
- [ ] Trace the starter. Find its output in the write system call and explain the file descriptor, byte count and return value.
- [ ] Write your first requirements under the prompts below. Commit the starter and your requirements with Git.

## Build and trace

Run these in the folder containing CMakeLists.txt. Keep the build on the local Linux filesystem so you can share the source on the external drive.

```sh
cmake -S . -B ~/build/reverse-proxy -DCMAKE_BUILD_TYPE=Debug
cmake --build ~/build/reverse-proxy
~/build/reverse-proxy/reverse_proxy
strace -e trace=write ~/build/reverse-proxy/reverse_proxy
```

Expected program output is `Reverse proxy starter ready`. In the trace, descriptor 1 is standard output.

## Requirements to write

1. What should happen when a client sends a request to your proxy?
2. Which requests and backend configuration will your first version support?
3. How should concurrent clients and an unavailable backend be handled in the finished project?
4. What observable result would prove a request passed through the proxy?

Day 1 is complete when you can rebuild the program, explain its trace, and show your requirements in Git. The TCP listener is a later implementation exercise.
