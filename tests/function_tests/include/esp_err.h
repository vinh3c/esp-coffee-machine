#pragma once
#include <cstdlib>
constexpr int ESP_OK = 0;
constexpr int ESP_ERR_NO_MEM = 1;
inline void ESP_ERROR_CHECK(int result) { if (result != ESP_OK) std::abort(); }
