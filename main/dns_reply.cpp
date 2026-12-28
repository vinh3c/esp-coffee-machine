#include "dns_reply.h"

#include <cstring>

namespace dns_reply {
size_t build(uint8_t *packet, size_t length, size_t capacity, const uint8_t ip[4])
{
    constexpr size_t header = 12;
    if (length < header || (packet[2] & 0xF8) != 0 || packet[4] != 0 || packet[5] != 1) {
        return 0;  // Only standard queries with exactly one question.
    }
    size_t at = header;
    while (at < length && packet[at] != 0) {
        if (packet[at] > 63) {
            return 0;
        }
        at += packet[at] + 1u;
    }
    if (at + 5 > length) {
        return 0;
    }
    const uint8_t *question = packet + at + 1;
    const bool address = question[0] == 0 && question[1] == 1 && question[2] == 0 && question[3] == 1;
    at += 5;
    packet[2] = 0x84 | (packet[2] & 0x01);
    packet[3] = 0;
    std::memset(packet + 6, 0, 6);
    if (!address) {
        return at;  // An empty answer makes clients fall back from AAAA to A.
    }
    const uint8_t answer[] = {0xC0, 0x0C, 0, 1, 0, 1, 0, 0, 0, 0, 0, 4, ip[0], ip[1], ip[2], ip[3]};
    if (at + sizeof(answer) > capacity) {
        return 0;
    }
    std::memcpy(packet + at, answer, sizeof(answer));
    packet[7] = 1;
    return at + sizeof(answer);
}
}
