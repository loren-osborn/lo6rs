#include <lo6rs/virtual_filesystem.hpp>
#include <iostream>
#include <map>
#include <sstream>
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
struct CTag {
    using Dependencies = CDependencies<>;
};
class CMemoryFilesystem final : public CVirtualFilesystem {
public:
    std::vector<std::string> files{"z.res", "a.res", "sub/b.res", "a.res", "ignore.txt"};
    std::map<std::string, std::string> contents{
        {"assets/a.res", "1"}, {"assets/sub/b.res", "2"}, {"assets/z.res", "3"}};
    mutable int opens = 0;
    std::vector<std::string> list_files(std::string_view directory, bool recursive) const override {
        CHECK(directory == "assets");
        auto result = files;
        if (!recursive)
            std::erase_if(result, [](const auto& p) { return p.find('/') != std::string::npos; });
        return result;
    }
    std::unique_ptr<std::istream> open_read(std::string_view path) const override {
        ++opens;
        return std::make_unique<std::istringstream>(contents.at(std::string(path)));
    }
};
int main() {
    try {
        auto fs = std::make_shared<CMemoryFilesystem>();
        auto map = [](std::string_view p) -> std::optional<std::string> {
            if (!p.ends_with(".res"))
                return {};
            return std::string(p);
        };
        auto load = [](std::string_view p, std::istream& in) {
            CHECK(p.starts_with("assets/"));
            int n{};
            if (!(in >> n))
                throw std::runtime_error("invalid data");
            return std::make_unique<int>(n);
        };
        DynamicResourceList<int, CTag> list({"assets", "Assets"});
        CHECK(discover_virtual_files(list, fs, "assets", map, load, true) ==
              std::vector<std::int32_t>({0, 1, 2}));
        CHECK(fs->opens == 0 && !list.resident(0) && !list.resident(1));
        list.retain(1);
        CHECK(list.count(1) == 1 && fs->opens == 0);
        list.release(1);
        CHECK(list.findCanonicalId("sub/b.res") == 1 && list.get(1) == 2 && fs->opens == 1);
        fs->contents["assets/sub/b.res"] = "22";
        CHECK(list.get(1) == 2 && list.purge() == 1 && list.get(1) == 22 && fs->opens == 2);
        THROWS(discover_virtual_files(list, fs, "assets", map, load, true));
        CHECK(list.size() == 3);
        fs->contents.erase("assets/z.res");
        THROWS(list.get(2));
        CHECK(!list.resident(2));
        fs->contents["assets/z.res"] = "invalid";
        THROWS(list.get(2));
        CHECK(!list.resident(2));
        fs->contents["assets/z.res"] = "33";
        CHECK(list.get(2) == 33);
        DynamicResourceList<int, CTag> other({"other", "Other"});
        auto same = [](std::string_view) -> std::optional<std::string> { return "same"; };
        THROWS(discover_virtual_files(other, fs, "assets", same, load));
        CHECK(other.size() == 0);
        for (auto path : {"../outside", "/absolute", "a//b", "a/./b", "a\\b", "C:drive", "a/"}) {
            fs->files = {"a.res", path};
            THROWS(discover_virtual_files(other, fs, "assets", map, load, true));
            CHECK(other.size() == 0);
        }
        fs->files = {"a.res"};
        StaticResourceList<int, CTag> sealed({"sealed", "Sealed"});
        sealed.seal();
        THROWS(discover_virtual_files(sealed, fs, "assets", map, load));
        CHECK(sealed.size() == 0);
        THROWS(discover_virtual_files(other, fs, "../assets", map, load));
        THROWS(discover_virtual_files(other, std::shared_ptr<const CVirtualFilesystem>{}, "assets",
                                      map, load));
        auto decoder = [state = std::make_unique<int>(40)](std::string_view,
                                                           std::istream&) mutable {
            return std::make_unique<int>(++*state);
        };
        CHECK(discover_virtual_files(other, fs, "assets", map, std::move(decoder)).size() == 1);
        std::weak_ptr<CMemoryFilesystem> weak = fs;
        fs.reset();
        CHECK(!weak.expired() && other.get(0) == 41);
        std::cout << "virtual filesystem discovery PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
