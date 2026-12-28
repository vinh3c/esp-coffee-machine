#pragma once

namespace function_tests {
// Commands only: the valve has no physical position feedback.
void initialize();
bool valve_active();
bool start_valve();
void stop_valve();
}
