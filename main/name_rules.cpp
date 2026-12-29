#include "name_rules.h"

#include <cstdio>
#include <cstring>

namespace name_rules {
namespace {
constexpr char name_marker[] = "__NAME__";
constexpr char version_marker[] = "__VERSION__";
constexpr char prefix[] = "espcoffee-name:";
}

bool is_valid(const std::string &name)
{
    if (name.empty() || name.size() > max_length || name.front() == '-' || name.back() == '-') {
        return false;
    }
    for (const char c : name) {
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) {
            return false;
        }
    }
    return true;
}

std::string ap_ssid(const std::string &name, const std::string &default_name,
                    uint8_t mac4, uint8_t mac5)
{
    char suffix[6];
    std::snprintf(suffix, sizeof(suffix), "-%02X%02X", mac4, mac5);
    return (name == default_name ? std::string("CoffeeMachine") : name) + suffix;
}

std::string fill(const char *text, const std::string &name, const std::string &version)
{
    std::string result;
    result.reserve(std::strlen(text) + 128);
    while (true) {
        const char *named = std::strstr(text, name_marker);
        const char *versioned = std::strstr(text, version_marker);
        const bool is_version = versioned && (!named || versioned < named);
        const char *found = is_version ? versioned : named;
        if (!found) {
            return result += text;
        }
        result.append(text, found);
        result += is_version ? version : name;
        text = found + (is_version ? sizeof(version_marker) : sizeof(name_marker)) - 1;
    }
}

std::string beacon(const std::string &name)
{
    return prefix + name;
}

std::string parse_beacon(const char *data, size_t length)
{
    constexpr size_t size = sizeof(prefix) - 1;
    if (length <= size || std::memcmp(data, prefix, size) != 0) {
        return "";
    }
    const std::string name(data + size, length - size);
    return is_valid(name) ? name : "";
}
}
