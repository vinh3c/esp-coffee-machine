#include "version.h"

#include <cstdlib>

namespace version {
namespace {
struct Parsed {
    unsigned long part[3];
    bool prerelease;
};

bool parse(const char *text, Parsed &out)
{
    out = Parsed{};
    if (*text == 'v' || *text == 'V') {
        ++text;
    }
    int count = 0;
    while (true) {
        if (*text < '0' || *text > '9') {
            return false;
        }
        char *end = nullptr;
        out.part[count++] = std::strtoul(text, &end, 10);
        text = end;
        if (*text != '.' || count == 3) {
            break;
        }
        ++text;
    }
    out.prerelease = *text == '-';
    return *text == '\0' || *text == '-' || *text == '+';
}
}

bool is_newer(const char *candidate, const char *current)
{
    Parsed a, b;
    if (!parse(candidate, a)) {
        return false;
    }
    if (!parse(current, b)) {
        return true;
    }
    for (int i = 0; i < 3; ++i) {
        if (a.part[i] != b.part[i]) {
            return a.part[i] > b.part[i];
        }
    }
    return b.prerelease && !a.prerelease;
}
}
