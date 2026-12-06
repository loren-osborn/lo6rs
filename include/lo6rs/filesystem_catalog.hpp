/** @file
 * @brief Optional native filesystem discovery for lazy catalog entries.
 */
#pragma once
#include <lo6rs/catalogs.hpp>
#include <algorithm>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <type_traits>
#include <utility>
#include <vector>

namespace lo6rs::resources {
/// Optional discovery policy, not a dependency of the core catalog API.
/// Map receives a relative path and returns optional<string> (canonical name)
/// or transitional optional<Name>; Load receives an
/// absolute path when the resource is first dereferenced or explicitly loaded.
/// The default scans only direct children; recursive scans do not follow symlinks.
template <class List, class Map, class Load>
std::vector<std::int32_t> discover_directory(List& list, const std::filesystem::path& directory,
                                             Map&& map, Load&& load, bool recursive_bool = false) {
    namespace fs = std::filesystem;
    auto root = fs::absolute(directory).lexically_normal();
    if (!fs::is_directory(root))
        throw std::invalid_argument("resource discovery requires a directory");
    memory::Vector<fs::path> files;
    auto collect = [&](const fs::directory_entry& entry) {
        if (fs::is_regular_file(entry.symlink_status()))
            files.push_back(entry.path().lexically_relative(root));
    };
    if (recursive_bool)
        for (auto& entry : fs::recursive_directory_iterator(root))
            collect(entry);
    else
        for (auto& entry : fs::directory_iterator(root))
            collect(entry);
    std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) {
        return a.generic_u8string() < b.generic_u8string();
    });
    struct CPending {
        CName m_name;
        fs::path m_file;
    };
    memory::Vector<CPending> pending;
    memory::Set<memory::String> programmatic, human;
    auto existing = [&](std::string_view name, bool readable_bool) {
        try {
            (void)list.findId(name, readable_bool);
            return true;
        } catch (const std::out_of_range&) {
            return false;
        }
    };
    for (auto& relative : files) {
        auto mapped = std::invoke(map, relative);
        if (!mapped)
            continue;
        auto name = [&] {
            if constexpr (std::same_as<std::remove_cvref_t<decltype(*mapped)>, CName>)
                return std::move(*mapped);
            else {
                std::string_view canonical(*mapped);
                return CName{canonical, canonical};
            }
        }();
        name.validate();
        if (existing(name.m_programmatic, false) || existing(name.m_human, true) ||
            !programmatic.insert(name.m_programmatic).second || !human.insert(name.m_human).second)
            throw std::invalid_argument("duplicate discovered resource name");
        pending.push_back({std::move(name), root / relative});
    }
    if constexpr (!List::DYNAMIC)
        if (list.sealed() && !pending.empty())
            throw std::logic_error("sealed static resource list");
    // All deferred loader closures share the explicitly supplied callable;
    // this supports move-only state without requiring copyable resource data.
    auto decoder_ptr = memory::make_shared<std::decay_t<Load>>(std::forward<Load>(load));
    std::vector<std::int32_t> ids;
    ids.reserve(pending.size());
    for (auto& item : pending)
        ids.push_back(
            list.append(std::move(item.m_name), [decoder_ptr, file = std::move(item.m_file)] {
                return std::invoke(*decoder_ptr, file);
            }));
    return ids;
}
} // namespace lo6rs::resources
