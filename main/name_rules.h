#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

// Hardware-independent rules for the board name.
namespace name_rules {
// The setup network is "<name>-XXXX" and an SSID holds 32 bytes. This also fits
// the DHCP host name and leaves mDNS room for a conflict suffix.
constexpr size_t max_length = 27;

// Lowercase ASCII letters, digits and inner hyphens.
bool is_valid(const std::string &name);

// The default name keeps the original setup network, so printed QR codes work.
std::string ap_ssid(const std::string &name, const std::string &default_name,
                    uint8_t mac4, uint8_t mac5);

// Replaces every "__NAME__", "__VERSION__" and "__BUILD__" in an embedded page.
// Valid names, release tags and build hashes need no escaping.
std::string fill(const char *text, const std::string &name, const std::string &version = "",
                 const std::string &build = "");

// What coffee machine boards broadcast to find others with the same name.
std::string beacon(const std::string &name);
// Returns the name in a received beacon, or an empty string.
std::string parse_beacon(const char *data, size_t length);
}
