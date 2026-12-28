#pragma once

namespace version {
// Compares MAJOR.MINOR[.PATCH], with an optional leading "v". A suffix such as
// "-dev" ranks below the plain version. Unreadable candidates are never newer.
bool is_newer(const char *candidate, const char *current);
}
