/** @file
 * @brief SDK-independent virtual file access and lazy resource discovery.
 */
#pragma once
#include <lo6rs/catalogs.hpp>
#include <algorithm>
#include <cstdint>
#include <functional>
#include <istream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace lo6rs::resources {
/// Read-only namespace. Paths are slash-separated, case-sensitive logical
/// paths, not host filesystem paths. Listing returns regular files relative
/// to the requested directory; an empty directory denotes the virtual root.
class CVirtualFilesystem {
public:
    virtual ~CVirtualFilesystem() = default;
    virtual std::vector<std::string> list_files(std::string_view directory,
                                                bool recursive) const = 0;
    virtual std::unique_ptr<std::istream> open_read(std::string_view path) const = 0;
};

namespace virtual_filesystem_detail {
inline void validate_path(std::string_view path, bool allow_root = false) {
    if (path.empty() && allow_root)
        return;
    if (path.empty() || path.find_first_of("\\:") != std::string_view::npos ||
        path.find('\0') != std::string_view::npos)
        throw std::invalid_argument("invalid virtual filesystem path");
    while (true) {
        const auto slash = path.find('/');
        const auto component = path.substr(0, slash);
        if (component.empty() || component == "." || component == "..")
            throw std::invalid_argument("invalid virtual filesystem path component");
        if (slash == std::string_view::npos)
            break;
        path.remove_prefix(slash + 1);
    }
}
inline std::string join(std::string_view directory, std::string_view path) {
    if (directory.empty())
        return std::string(path);
    return std::string(directory) + '/' + std::string(path);
}
} // namespace virtual_filesystem_detail

/// The backend and move-only decoder are shared by deferred loaders. A decoder
/// receives the full logical path and a borrowed stream, valid for its call.
/// No payload is opened during discovery. Duplicate virtual paths are collapsed
/// before mapping; distinct paths mapping to the same catalog name are errors.
template <class List, class Map, class Load>
std::vector<std::int32_t>
discover_virtual_files(List& list, std::shared_ptr<const CVirtualFilesystem> filesystem,
                       std::string_view directory, Map&& map, Load&& load, bool recursive = false) {
    using namespace virtual_filesystem_detail;
    if (!filesystem)
        throw std::invalid_argument("null virtual filesystem");
    validate_path(directory, true);
    auto files = filesystem->list_files(directory, recursive);
    for (const auto& path : files) {
        validate_path(path);
        if (!recursive && path.find('/') != std::string::npos)
            throw std::invalid_argument("nonrecursive virtual listing returned a nested path");
    }
    std::sort(files.begin(), files.end());
    files.erase(std::unique(files.begin(), files.end()), files.end());
    struct CPending {
        CName name;
        std::string path;
    };
    memory::Vector<CPending> pending;
    memory::Set<memory::String> programmatic, human;
    auto existing = [&](std::string_view name, bool readable) {
        try {
            (void)list.findId(name, readable);
            return true;
        } catch (const std::out_of_range&) {
            return false;
        }
    };
    for (const auto& relative : files) {
        auto mapped = std::invoke(map, std::string_view(relative));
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
        pending.push_back({std::move(name), join(directory, relative)});
    }
    if constexpr (!List::dynamic)
        if (list.sealed() && !pending.empty())
            throw std::logic_error("sealed static resource list");
    auto decoder = memory::make_shared<std::decay_t<Load>>(std::forward<Load>(load));
    std::vector<std::int32_t> ids;
    ids.reserve(pending.size());
    for (auto& item : pending)
        ids.push_back(
            list.append(std::move(item.name), [filesystem, decoder, path = std::move(item.path)] {
                auto stream = filesystem->open_read(path);
                if (!stream || !*stream)
                    throw std::runtime_error("cannot open virtual resource: " + path);
                auto value = std::invoke(*decoder, std::string_view(path), *stream);
                if (stream->bad())
                    throw std::runtime_error("virtual resource read failed: " + path);
                return value;
            }));
    return ids;
}
} // namespace lo6rs::resources
