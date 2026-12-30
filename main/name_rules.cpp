#include "name_rules.h"

#include <cstdio>
#include <cstring>

namespace name_rules {
namespace {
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

std::string fill(const char *text, const std::string &name, const std::string &version,
                 const std::string &build)
{
    const struct {
        const char *marker;
        const std::string &value;
    } fields[] = {{"__NAME__", name}, {"__VERSION__", version}, {"__BUILD__", build}};
    std::string result;
    result.reserve(std::strlen(text) + 128);
    while (true) {
        const char *found = nullptr;
        const char *next = nullptr;
        const std::string *value = nullptr;
        for (const auto &field : fields) {
            const char *at = std::strstr(text, field.marker);
            if (at && (!found || at < found)) {
                found = at;
                next = at + std::strlen(field.marker);
                value = &field.value;
            }
        }
        if (!found) {
            return result += text;
        }
        result.append(text, found);
        result += *value;
        text = next;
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
