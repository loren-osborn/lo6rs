#include <lo6rs/physfs.hpp>
#include <iostream>
#include <iterator>
using namespace lo6rs::resources;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught);                                                                  \
    } while (false)
struct CTag {
    using Dependencies = CDependencies<>;
};
struct CSession {
    explicit CSession(const char* executable) {
        LO6RS_TEST_CHECK(PHYSFS_init(executable));
    }
    ~CSession() {
        if (PHYSFS_isInit())
            (void)PHYSFS_deinit();
    }
};
int main(int argc, char** argv) {
    try {
        LO6RS_TEST_CHECK(argc == 2);
        auto fs = std::make_shared<CPhysFSFilesystem>();
        LO6RS_TEST_THROWS(fs->openRead("assets/a.res"));
        CSession session(argv[0]);
        const auto root = std::filesystem::path(argv[1]);
        const auto base = root / "000-base.zip", patch = root / "020-patch.zip";
        LO6RS_TEST_THROWS(mount_physfs_packs({base, base}));
        LO6RS_TEST_THROWS(mount_physfs_packs({base, root / "999-missing.zip"}));
        LO6RS_TEST_CHECK(!PHYSFS_getMountPoint(physfs_detail::native_path(base).c_str()));
        mount_physfs_packs({patch, base}); // intentionally reverse argument order
        LO6RS_TEST_THROWS(mount_physfs_packs({base}));
        LO6RS_TEST_CHECK(
            fs->listFiles("assets", false) ==
            std::vector<std::string>({"a.res", "bulk.bin", "empty.res", "extra.txt", "z.res"}));
        LO6RS_TEST_CHECK(fs->listFiles("assets", true) ==
                         std::vector<std::string>({"a.res", "bulk.bin", "empty.res", "extra.txt",
                                                   "sub/b.res", "sub/c.res", "z.res"}));
        auto read = [&](std::string_view path) {
            auto in = fs->openRead(path);
            return std::string(std::istreambuf_iterator<char>(*in), {});
        };
        LO6RS_TEST_CHECK(read("assets/a.res") == "11" && read("assets/sub/b.res") == "2");
        LO6RS_TEST_CHECK(read("assets/bulk.bin") == std::string(20000, 'y'));
        LO6RS_TEST_CHECK(read("assets/empty.res").empty());
        LO6RS_TEST_THROWS(fs->openRead("assets/missing"));
        LO6RS_TEST_THROWS(fs->openRead("../outside"));
        LO6RS_TEST_THROWS(fs->listFiles("assets/a.res", true));
        LO6RS_TEST_THROWS(fs->listFiles("absent", true));
        DynamicResourceList<int, CTag> catalog({"packs", "Packs"});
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
                LO6RS_TEST_CHECK(input >> value);
                return std::make_unique<int>(value);
            },
            true);
        LO6RS_TEST_CHECK(ids.size() == 4 && loads == 0);
        auto id = catalog.findCanonicalId("a.res");
        LO6RS_TEST_CHECK(catalog.get(id) == 11 && loads == 1);
        LO6RS_TEST_CHECK(PHYSFS_unmount(physfs_detail::native_path(patch).c_str()));
        LO6RS_TEST_CHECK(catalog.get(id) == 11 && catalog.purge() == 1 && catalog.get(id) == 1 &&
                         loads == 2);
        LO6RS_TEST_CHECK(catalog.findCanonicalId("a.res") == id);
        LO6RS_TEST_THROWS(catalog.get(catalog.findCanonicalId("sub/c.res")));
        LO6RS_TEST_CHECK(PHYSFS_unmount(physfs_detail::native_path(base).c_str()));
        mount_physfs_packs({base}, "mounted");
        LO6RS_TEST_CHECK(read("mounted/assets/bulk.bin") == std::string(20000, 'x'));
        LO6RS_TEST_CHECK(PHYSFS_unmount(physfs_detail::native_path(base).c_str()));
        LO6RS_TEST_CHECK(PHYSFS_deinit());
        LO6RS_TEST_THROWS(fs->listFiles("", true));
        std::cout << "PhysicsFS archive overlay PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
