#include "name_rules.h"

#include <cstdio>
#include <cstring>

namespace name_rules {
namespace {
constexpr char marker[] = "__NAME__";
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

std::string fill(const char *text, const std::string &name)
{
    std::string result;
    while (const char *found = std::strstr(text, marker)) {
        result.append(text, found);
        result += name;
        text = found + sizeof(marker) - 1;
    }
    return result += text;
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
