#pragma once

namespace function_tests {
enum class Output { none, valve, heater };

// Electrical commands only, with no physical feedback.
void initialize();
Output active_output();
bool start(Output output);
void stop(Output output);
}
