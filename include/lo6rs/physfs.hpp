#pragma once
#include <lo6rs/virtual_filesystem.hpp>
#include <physfs.h>
#include <array>
#include <filesystem>
#include <streambuf>

#if PHYSFS_VER_MAJOR < 3
#error "LO6RS requires PhysicsFS 3.x or later"
#endif

namespace lo6rs::resources {
namespace physfs_detail {
inline std::runtime_error failure(std::string_view operation, std::string_view path = {}) {
    const auto* reason_ptr = PHYSFS_getErrorByCode(PHYSFS_getLastErrorCode());
    return std::runtime_error(std::string(operation) + " " + std::string(path) + ": " +
                              (reason_ptr ? reason_ptr : "PhysicsFS error"));
}
inline void require_initialized() {
    if (!PHYSFS_isInit())
        throw std::logic_error("PhysicsFS must be initialized by the application");
}
struct CCloseFile {
    void operator()(PHYSFS_File* file_ptr) const noexcept {
        if (file_ptr)
            (void)PHYSFS_close(file_ptr);
    }
};
using File = std::unique_ptr<PHYSFS_File, CCloseFile>;
struct CFreeList {
    void operator()(char** list_ptr) const noexcept {
        if (list_ptr)
            PHYSFS_freeList(list_ptr);
    }
};
using List = std::unique_ptr<char*, CFreeList>;
// Bounded buffering; no whole-archive or whole-file materialization. A negative
// read is an I/O error, not EOF. Seeking is deliberately not supported.
class CInputBuffer final : public std::streambuf {
    File m_pFile;
    std::array<char, 8192> m_buffer{};

protected:
    int_type underflow() override {
        if (gptr() && gptr() < egptr())
            return traits_type::to_int_type(*gptr());
        auto count = PHYSFS_readBytes(m_pFile.get(), m_buffer.data(), m_buffer.size());
        if (count < 0)
            throw failure("read virtual file");
        if (!count)
            return traits_type::eof();
        setg(m_buffer.data(), m_buffer.data(), m_buffer.data() + count);
        return traits_type::to_int_type(*gptr());
    }

public:
    explicit CInputBuffer(File file_ptr) : m_pFile(std::move(file_ptr)) {}
};
class CInput final : public std::istream {
    CInputBuffer m_buffer;

public:
    explicit CInput(File file_ptr) : std::istream(nullptr), m_buffer(std::move(file_ptr)) {
        rdbuf(&m_buffer);
        exceptions(std::ios::badbit);
    }
};
inline std::string native_path(const std::filesystem::path& path) {
    const auto text = std::filesystem::absolute(path).lexically_normal().u8string();
    return std::string(text.begin(), text.end());
}
} // namespace physfs_detail

// Borrows the application-managed global PhysicsFS search path. Keep PhysicsFS
// initialized until all streams have closed and deferred catalog loaders cease.
class CPhysFSFilesystem final : public CVirtualFilesystem {
    static void collect(std::string_view directory, std::string_view relative, bool recursive_bool,
                        std::vector<std::string>& files) {
        using namespace virtual_filesystem_detail;
        const auto query = relative.empty() ? std::string(directory) : join(directory, relative);
        physfs_detail::List entries_ptr(PHYSFS_enumerateFiles(query.c_str()));
        if (!entries_ptr)
            throw physfs_detail::failure("enumerate", query);
        for (auto p_ptr = entries_ptr.get(); *p_ptr; ++p_ptr) {
            std::string_view name(*p_ptr);
            validate_path(name);
            if (name.find('/') != std::string_view::npos)
                throw std::runtime_error("invalid PhysicsFS directory entry");
            auto child = join(relative, name);
            auto full = join(directory, child);
            PHYSFS_Stat status{};
            if (!PHYSFS_stat(full.c_str(), &status))
                throw physfs_detail::failure("stat", full);
            if (status.filetype == PHYSFS_FILETYPE_REGULAR)
                files.push_back(std::move(child));
            else if (recursive_bool && status.filetype == PHYSFS_FILETYPE_DIRECTORY)
                collect(directory, child, true, files);
        }
    }

public:
    std::vector<std::string> listFiles(std::string_view directory,
                                       bool recursive_bool) const override {
        physfs_detail::require_initialized();
        virtual_filesystem_detail::validate_path(directory, true);
        if (!directory.empty()) {
            PHYSFS_Stat status{};
            const std::string path(directory);
            if (!PHYSFS_stat(path.c_str(), &status))
                throw physfs_detail::failure("stat", path);
            if (status.filetype != PHYSFS_FILETYPE_DIRECTORY)
                throw std::invalid_argument("virtual discovery requires a directory");
        }
        std::vector<std::string> files;
        collect(directory, {}, recursive_bool, files);
        std::sort(files.begin(), files.end());
        files.erase(std::unique(files.begin(), files.end()), files.end());
        return files;
    }
    std::unique_ptr<std::istream> openRead(std::string_view path) const override {
        physfs_detail::require_initialized();
        virtual_filesystem_detail::validate_path(path);
        const std::string name(path);
        physfs_detail::File file_ptr(PHYSFS_openRead(name.c_str()));
        if (!file_ptr)
            throw physfs_detail::failure("open", name);
        return std::make_unique<physfs_detail::CInput>(std::move(file_ptr));
    }
};

// Explicit pack set, not an automatic host-directory scan. Later filename
// sorts win; all new mounts precede existing mounts. The caller owns successful
// mounts and may unmount them after closing streams. Duplicate basenames are
// rejected instead of introducing a machine-dependent precedence tie.
inline void mount_physfs_packs(std::vector<std::filesystem::path> packs,
                               std::string_view mount_point = {}) {
    physfs_detail::require_initialized();
    virtual_filesystem_detail::validate_path(mount_point, true);
    std::sort(packs.begin(), packs.end(), [](const auto& a, const auto& b) {
        return a.filename().u8string() < b.filename().u8string();
    });
    std::vector<std::string> paths;
    paths.reserve(packs.size());
    for (std::size_t i = 0; i < packs.size(); ++i) {
        if (i && packs[i - 1].filename() == packs[i].filename())
            throw std::invalid_argument("duplicate pack filename");
        auto path = physfs_detail::native_path(packs[i]);
        if (PHYSFS_getMountPoint(path.c_str()))
            throw std::invalid_argument("pack already mounted: " + path);
        paths.push_back(std::move(path));
    }
    const std::string mount(mount_point);
    std::size_t mounted = 0;
    try {
        for (const auto& path : paths) {
            if (!PHYSFS_mount(path.c_str(), mount.empty() ? nullptr : mount.c_str(), 0))
                throw physfs_detail::failure("mount", path);
            ++mounted;
        }
    } catch (...) {
        bool restored_bool = true;
        while (mounted)
            if (!PHYSFS_unmount(paths[--mounted].c_str()))
                restored_bool = false;
        if (!restored_bool)
            throw std::runtime_error("PhysicsFS mount failed and rollback was incomplete");
        throw;
    }
}
} // namespace lo6rs::resources
