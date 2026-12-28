#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace wifi_manager {
enum class State { unconfigured, connecting, connected, disconnected };

struct Status {
    State state = State::unconfigured;
    std::string ssid;      // Network in use or being tried.
    std::string ip;        // Set while connected.
    std::string error;     // Why the last submitted network failed.
    bool ap_active = false;
    std::string ap_ssid;
};

struct Network {
    std::string ssid;
    int rssi;
    bool secured;
};

void start();
Status status();

// Protects device changes from the home network. Starts as the generated
// password of the setup access point; empty means that none is required.
std::string web_password();

// Accepts an empty password, or 8 to 32 printable ASCII characters.
bool is_valid_web_password(const std::string &password);
bool set_web_password(const std::string &password);

// True for a client of the setup access point, which already proved it knows
// the password. `ip` is in network byte order.
bool is_setup_client(uint32_t ip);
const char *setup_address();

// Tries the network and saves it only after an address is obtained.
bool submit(const std::string &ssid, const std::string &password);

// Erases the saved network, restores the generated web password and opens the
// setup access point.
void forget();

// Returns false while the radio is busy connecting.
bool scan(std::vector<Network> &networks);
}
