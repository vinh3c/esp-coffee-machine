#pragma once

#include <cstdlib>

inline void ESP_ERROR_CHECK(int result)
{
    if (result != 0) {
        std::abort();
    }
}
