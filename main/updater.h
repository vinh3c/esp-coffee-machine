#pragma once

#include <cstddef>
#include <string>

namespace updater {
enum class State { idle, checking, current, available, installing, restarting, failed };

struct Status {
    State state = State::idle;
    int progress = 0;          // Percent, while installing.
    std::string latest;        // Version of the released image, once checked.
    std::string error;
    std::string rolled_back;   // Version that was abandoned after a failed start.
    bool confirmed = true;     // False while a new image is still on trial.
};

void initialize();
Status status();

// Each starts a background job. Returns false if another job is running.
bool check();
bool install(const std::string &expected_version);

// Installs an image supplied by `read`, which returns the number of bytes read
// or a value <= 0 on failure. Blocks until done, then schedules a restart.
using Reader = int (*)(void *context, char *buffer, size_t capacity);
bool install_from(Reader read, void *context, size_t size);

// Keeps a newly installed image. Until this is called, any reset returns to
// the previous one.
void confirm();
[[noreturn]] void roll_back();
}
