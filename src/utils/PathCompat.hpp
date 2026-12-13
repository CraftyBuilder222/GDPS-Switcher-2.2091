#pragma once

// Geode v6 replaced std::filesystem with asp::fs (dirs::getSaveDir() and
// Mod::getSaveDir() now return asp::fs::Path). These helpers keep the rest of
// the mod on std::filesystem and convert at the boundary, so they compile
// whichever type the Geode API returns.

#include <Geode/Geode.hpp>
#include <filesystem>
#include <string>
#include <type_traits>

#if __has_include(<asp/fs/std.hpp>)
#include <asp/fs/std.hpp>
#endif

namespace gdpscompat {

template <class P>
inline std::filesystem::path toStd(P const& p) {
    if constexpr (std::is_same_v<std::decay_t<P>, std::filesystem::path>) {
        return p;
    } else {
        return p.toStdPath().unwrap();
    }
}

inline std::filesystem::path saveDir() {
    return toStd(geode::dirs::getSaveDir());
}

inline std::filesystem::path modSaveDir() {
    return toStd(geode::Mod::get()->getSaveDir());
}

inline std::string pathStr(std::filesystem::path const& p) {
    auto u = p.u8string();
    return std::string(reinterpret_cast<char const*>(u.data()), u.size());
}

} // namespace gdpscompat
