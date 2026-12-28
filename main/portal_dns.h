#pragma once

#include <cstdint>

namespace portal_dns {
// Answers DNS on the access point address only. `ip` is in network byte order.
void start(uint32_t ip);
}
