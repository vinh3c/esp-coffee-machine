#pragma once

#include <cstddef>
#include <cstdint>

namespace dns_reply {
// Turns the query in `packet` into a reply that points every A lookup to `ip`
// (four bytes, network order). Returns the reply size, or 0 to drop the packet.
size_t build(uint8_t *packet, size_t length, size_t capacity, const uint8_t ip[4]);
}
