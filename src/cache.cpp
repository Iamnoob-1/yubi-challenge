#include "bondcore/cache.hpp"

namespace bondcore {

uint64_t fnv1a64(const std::string& s) noexcept {
    uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : s) { h ^= c; h *= 1099511628211ULL; }
    return h;
}

} // namespace bondcore
