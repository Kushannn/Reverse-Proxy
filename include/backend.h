#ifndef BACKEND_H
#define BACKEND_H

#include <string>

struct BackendServer {
    std::string name;
    int port;
};

const BackendServer& select_backend();

#endif
