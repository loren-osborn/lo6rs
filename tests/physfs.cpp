#include <lo6rs/physfs.hpp>
#include <iostream>
#include <iterator>
using namespace lo6rs::resources;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct Tag {
    using dependencies = CDependencies<>;
};
struct CSession {
    explicit CSession(const char* executable) {
        CHECK(PHYSFS_init(executable));
    }
    ~CSession() {
        if (PHYSFS_isInit())
            (void)PHYSFS_deinit();
    }
};
int main(int argc, char** argv) {
    try {
        CHECK(argc == 2);
        auto fs = std::make_shared<CPhysFSFilesystem>();
        THROWS(fs->open_read("assets/a.res"));
        CSession session(argv[0]);
        const auto root = std::filesystem::path(argv[1]);
        const auto base = root / "000-base.zip", patch = root / "020-patch.zip";
        THROWS(mount_physfs_packs({base, base}));
        THROWS(mount_physfs_packs({base, root / "999-missing.zip"}));
        CHECK(!PHYSFS_getMountPoint(physfs_detail::native_path(base).c_str()));
        mount_physfs_packs({patch, base}); // intentionally reverse argument order
        THROWS(mount_physfs_packs({base}));
        CHECK(fs->list_files("assets", false) ==
              std::vector<std::string>({"a.res", "bulk.bin", "empty.res", "extra.txt", "z.res"}));
        CHECK(fs->list_files("assets", true) ==
              std::vector<std::string>({"a.res", "bulk.bin", "empty.res", "extra.txt", "sub/b.res",
                                        "sub/c.res", "z.res"}));
        auto read = [&](std::string_view path) {
            auto in = fs->open_read(path);
            return std::string(std::istreambuf_iterator<char>(*in), {});
        };
        CHECK(read("assets/a.res") == "11" && read("assets/sub/b.res") == "2");
        CHECK(read("assets/bulk.bin") == std::string(20000, 'y'));
        CHECK(read("assets/empty.res").empty());
        THROWS(fs->open_read("assets/missing"));
        THROWS(fs->open_read("../outside"));
        THROWS(fs->list_files("assets/a.res", true));
        THROWS(fs->list_files("absent", true));
        DynamicResourceList<int, Tag> catalog({"packs", "Packs"});
        int loads = 0;
        auto ids = discover_virtual_files(
            catalog, fs, "assets",
            [](std::string_view name) -> std::optional<std::string> {
                if (!name.ends_with(".res") || name == "empty.res")
                    return {};
                return std::string(name);
            },
            [&](std::string_view, std::istream& input) {
                ++loads;
                int value{};
                CHECK(input >> value);
                return std::make_unique<int>(value);
            },
            true);
        CHECK(ids.size() == 4 && loads == 0);
        auto id = catalog.find_canonical_id("a.res");
        CHECK(catalog.get(id) == 11 && loads == 1);
        CHECK(PHYSFS_unmount(physfs_detail::native_path(patch).c_str()));
        CHECK(catalog.get(id) == 11 && catalog.purge() == 1 && catalog.get(id) == 1 && loads == 2);
        CHECK(catalog.find_canonical_id("a.res") == id);
        THROWS(catalog.get(catalog.find_canonical_id("sub/c.res")));
        CHECK(PHYSFS_unmount(physfs_detail::native_path(base).c_str()));
        mount_physfs_packs({base}, "mounted");
        CHECK(read("mounted/assets/bulk.bin") == std::string(20000, 'x'));
        CHECK(PHYSFS_unmount(physfs_detail::native_path(base).c_str()));
        CHECK(PHYSFS_deinit());
        THROWS(fs->list_files("", true));
        std::cout << "PhysicsFS archive overlay PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
