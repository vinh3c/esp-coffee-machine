#include "dns_reply.h"
#include "name_rules.h"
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

void test_names()
{
    using name_rules::is_valid;
    for (const char *good : {"coffee", "coffee-dev", "a", "7", "may-pha-2", "a--b"}) {
        assert(is_valid(good));
    }
    for (const char *bad : {"", "-coffee", "coffee-", "-", "Coffee", "coffee dev", "coffee_dev",
                            "coffee.local", "c\xc3\xa0-phe", "__NAME__", "a<b"}) {
        assert(!is_valid(bad));
    }
    assert(is_valid(std::string(27, 'a')));
    assert(!is_valid(std::string(28, 'a')));
    assert(!is_valid(std::string("ab\0c", 4)));
}

void test_name_uses()
{
    using name_rules::ap_ssid;
    assert(ap_ssid("coffee", "coffee", 0xA4, 0x84) == "CoffeeMachine-A484");
    assert(ap_ssid("coffee-dev", "coffee", 0x0A, 0x04) == "coffee-dev-0A04");
    assert(ap_ssid(std::string(name_rules::max_length, 'a'), "coffee", 1, 2).size() == 32);

    using name_rules::fill;
    assert(fill("<title>__NAME__</title> __NAME__", "coffee-dev") == "<title>coffee-dev</title> coffee-dev");
    assert(fill("__NAME__", "a") == "a");
    assert(fill("no marker", "a") == "no marker");
    assert(fill("__VERSION__ __NAME__ __VERSION__", "a", "v1.2") == "v1.2 a v1.2");
    assert(fill("__BUILD__ __NAME__ __VERSION__", "a", "v1.2", "0ab1") == "0ab1 a v1.2");

    const std::string sent = name_rules::beacon("coffee-dev");
    assert(name_rules::parse_beacon(sent.data(), sent.size()) == "coffee-dev");
    for (size_t length = 0; length <= sent.size() - std::string("coffee-dev").size(); ++length) {
        assert(name_rules::parse_beacon(sent.data(), length).empty());
    }
    const std::string other = "something-else:coffee";
    assert(name_rules::parse_beacon(other.data(), other.size()).empty());
    const std::string bad = name_rules::beacon("Bad Name");
    assert(name_rules::parse_beacon(bad.data(), bad.size()).empty());
}
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    const std::string name = argv[1];
    if (name == "version") {
        test_version();
    } else if (name == "dns") {
        test_dns();
    } else if (name == "names") {
        test_names();
    } else {
        assert(name == "name_uses");
        test_name_uses();
    }
    return 0;
}
