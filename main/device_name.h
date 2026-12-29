#pragma once

#include <string>

#include "esp_netif.h"

// The board name: stored in NVS, used for mDNS, DHCP and the setup network.
// All network work runs on the Wi-Fi core.
namespace device_name {
struct Status {
    std::string name;      // Configured name.
    std::string hostname;  // What mDNS really answers to; differs after a conflict.
    std::string peer_ip;   // Another coffee machine board using the same name.
};

enum class Result { ok, invalid, taken, flash_failed };

// Loads the name and starts mDNS. Call once, after NVS and the network stack.
void start(esp_netif_t *station);
std::string get();
Status status();

// Refuses a name that another device answers to; `holder` receives its address.
// Blocks for up to two seconds.
Result set(const std::string &name, std::string &holder);
}
