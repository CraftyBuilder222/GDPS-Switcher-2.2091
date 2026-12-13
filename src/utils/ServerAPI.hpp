#pragma once

// Geode CLI 4 strips "include/" from dependency headers; older CLIs do not.
#if __has_include(<km7dev.server_api/ServerAPIEvents.hpp>)
#include <km7dev.server_api/ServerAPIEvents.hpp>
#else
#include <km7dev.server_api/include/ServerAPIEvents.hpp>
#endif
