#include <lo6rs/virtual_filesystem.hpp>
#include <iostream>
#include <map>
#include <sstream>
using namespace lo6rs::resources;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
struct CTag {
    using Dependencies = CDependencies<>;
};
class CMemoryFilesystem final : public CVirtualFilesystem {
public:
    std::vector<std::string> m_files{"z.res", "a.res", "sub/b.res", "a.res", "ignore.txt"};
    std::map<std::string, std::string> m_contents{
        {"assets/a.res", "1"}, {"assets/sub/b.res", "2"}, {"assets/z.res", "3"}};
    mutable int m_opens = 0;
    std::vector<std::string> listFiles(std::string_view directory,
                                       bool recursive_bool) const override {
        LO6RS_TEST_CHECK(directory == "assets");
        auto result = m_files;
        if (!recursive_bool)
            std::erase_if(result, [](const auto& p) { return p.find('/') != std::string::npos; });
        return result;
    }
    std::unique_ptr<std::istream> openRead(std::string_view path) const override {
        ++m_opens;
        return std::make_unique<std::istringstream>(m_contents.at(std::string(path)));
    }
};
int main() {
    try {
        auto fs_ptr = std::make_shared<CMemoryFilesystem>();
        auto map = [](std::string_view p) -> std::optional<std::string> {
            if (!p.ends_with(".res"))
                return {};
            return std::string(p);
        };
        auto load = [](std::string_view p, std::istream& in) {
            LO6RS_TEST_CHECK(p.starts_with("assets/"));
            int n{};
            if (!(in >> n))
                throw std::runtime_error("invalid data");
            return std::make_unique<int>(n);
        };
        DynamicResourceList<int, CTag> list({"assets", "Assets"});
        LO6RS_TEST_CHECK(discover_virtual_files(list, fs_ptr, "assets", map, load, true) ==
                         std::vector<std::int32_t>({0, 1, 2}));
        LO6RS_TEST_CHECK(fs_ptr->m_opens == 0 && !list.resident(0) && !list.resident(1));
        list.retain(1);
        LO6RS_TEST_CHECK(list.count(1) == 1 && fs_ptr->m_opens == 0);
        list.release(1);
        LO6RS_TEST_CHECK(list.findCanonicalId("sub/b.res") == 1 && list.get(1) == 2 &&
                         fs_ptr->m_opens == 1);
        fs_ptr->m_contents["assets/sub/b.res"] = "22";
        LO6RS_TEST_CHECK(list.get(1) == 2 && list.purge() == 1 && list.get(1) == 22 &&
                         fs_ptr->m_opens == 2);
        LO6RS_TEST_THROWS(discover_virtual_files(list, fs_ptr, "assets", map, load, true));
        LO6RS_TEST_CHECK(list.size() == 3);
        fs_ptr->m_contents.erase("assets/z.res");
        LO6RS_TEST_THROWS(list.get(2));
        LO6RS_TEST_CHECK(!list.resident(2));
        fs_ptr->m_contents["assets/z.res"] = "invalid";
        LO6RS_TEST_THROWS(list.get(2));
        LO6RS_TEST_CHECK(!list.resident(2));
        fs_ptr->m_contents["assets/z.res"] = "33";
        LO6RS_TEST_CHECK(list.get(2) == 33);
        DynamicResourceList<int, CTag> other({"other", "Other"});
        auto same = [](std::string_view) -> std::optional<std::string> { return "same"; };
        LO6RS_TEST_THROWS(discover_virtual_files(other, fs_ptr, "assets", same, load));
        LO6RS_TEST_CHECK(other.size() == 0);
        for (auto path_ptr :
             {"../outside", "/absolute", "a//b", "a/./b", "a\\b", "C:drive", "a/"}) {
            fs_ptr->m_files = {"a.res", path_ptr};
            LO6RS_TEST_THROWS(discover_virtual_files(other, fs_ptr, "assets", map, load, true));
            LO6RS_TEST_CHECK(other.size() == 0);
        }
        fs_ptr->m_files = {"a.res"};
        StaticResourceList<int, CTag> sealed({"sealed", "Sealed"});
        sealed.seal();
        LO6RS_TEST_THROWS(discover_virtual_files(sealed, fs_ptr, "assets", map, load));
        LO6RS_TEST_CHECK(sealed.size() == 0);
        LO6RS_TEST_THROWS(discover_virtual_files(other, fs_ptr, "../assets", map, load));
        LO6RS_TEST_THROWS(discover_virtual_files(other, std::shared_ptr<const CVirtualFilesystem>{},
                                                 "assets", map, load));
        auto decoder = [state_ptr = std::make_unique<int>(40)](std::string_view,
                                                               std::istream&) mutable {
            return std::make_unique<int>(++*state_ptr);
        };
        LO6RS_TEST_CHECK(
            discover_virtual_files(other, fs_ptr, "assets", map, std::move(decoder)).size() == 1);
        std::weak_ptr<CMemoryFilesystem> weak_ptr = fs_ptr;
        fs_ptr.reset();
        LO6RS_TEST_CHECK(!weak_ptr.expired() && other.get(0) == 41);
        std::cout << "virtual filesystem discovery PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
