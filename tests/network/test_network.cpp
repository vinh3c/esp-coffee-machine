#include "dns_reply.h"
#include "version.h"

#undef NDEBUG
#include <cassert>
#include <cstring>
#include <string>

namespace {
void test_version()
{
    using version::is_newer;
    assert(is_newer("v1.2", "v1.1"));
    assert(is_newer("v1.10", "v1.9"));
    assert(is_newer("1.1.1", "v1.1"));
    assert(is_newer("v1.0", "0.0.0-dev"));
    assert(is_newer("v2.0", "v2.0-rc1"));
    assert(!is_newer("v1.1", "v1.1"));
    assert(!is_newer("v1.1.0", "v1.1"));
    assert(!is_newer("v1.1", "v1.2"));
    assert(!is_newer("v2.0-rc1", "v2.0"));
    assert(!is_newer("", "v1.0"));
    assert(!is_newer("latest", "v1.0"));
    assert(!is_newer("v1.", "v0.9"));
}

const uint8_t ip[4] = {10, 73, 42, 1};

void test_dns()
{
    const uint8_t query[] = {0x12, 0x34, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0,
                             1, 'a', 2, 'v', 'n', 0, 0, 1, 0, 1};
    uint8_t packet[64];
    std::memcpy(packet, query, sizeof(query));
    const size_t size = dns_reply::build(packet, sizeof(query), sizeof(packet), ip);
    assert(size == sizeof(query) + 16);
    assert(packet[0] == 0x12 && packet[1] == 0x34 && (packet[2] & 0x80) && packet[7] == 1);
    assert(std::memcmp(packet + size - 4, ip, 4) == 0);

    std::memcpy(packet, query, sizeof(query));
    packet[19] = 28;  // AAAA gets an empty reply.
    assert(dns_reply::build(packet, sizeof(query), sizeof(packet), ip) == sizeof(query));
    assert(packet[7] == 0);

    // Truncated at any point, the query is dropped without reading past it.
    for (size_t length = 0; length < sizeof(query); ++length) {
        std::memcpy(packet, query, sizeof(query));
        assert(dns_reply::build(packet, length, sizeof(packet), ip) == 0);
    }
    std::memcpy(packet, query, sizeof(query));
    assert(dns_reply::build(packet, sizeof(query), sizeof(query), ip) == 0);  // No room.
    std::memcpy(packet, query, sizeof(query));
    packet[12] = 0xC0;  // Compressed names are not valid in a question.
    assert(dns_reply::build(packet, sizeof(query), sizeof(packet), ip) == 0);
    std::memcpy(packet, query, sizeof(query));
    packet[2] |= 0x80;  // Never answer a reply.
    assert(dns_reply::build(packet, sizeof(query), sizeof(packet), ip) == 0);
}
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    const std::string name = argv[1];
    assert(name == "version" || name == "dns");
    name == "version" ? test_version() : test_dns();
    return 0;
}
