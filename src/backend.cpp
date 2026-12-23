#include "backend.h"

#include <vector>
#include <cstddef>

static const std::vector<BackendServer> backends = {
    {"Backend 1", 9000},
    {"Backend 2", 9001},
    {"Backend 3", 9002}
};

static std::size_t next_backend = 0;

const BackendServer& select_backend() {

    const BackendServer& selected =
        backends[next_backend];

    next_backend =
        (next_backend + 1) % backends.size();

    return selected;
}
