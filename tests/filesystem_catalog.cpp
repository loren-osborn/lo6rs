#include <lo6rs/filesystem_catalog.hpp>
#include <lo6rs/localization.hpp>
#include "temp_directory.hpp"
#include <fstream>
#include <iostream>
using namespace lo6rs;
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
int main() {
    try {
        CTestDirectory directory("lo6rs-discovery");
        auto root = directory.path();
        std::filesystem::create_directory(root / "sub");
        auto file = [&](const auto& path, int number) {
            std::ofstream out(root / path);
            out << number;
            LO6RS_TEST_CHECK(bool(out));
        };
        file("z.res", 3);
        file("a.res", 1);
        file("skip.txt", 5);
        file("sub/b.res", 2);
        int loads = 0;
        auto name = [](const std::filesystem::path& relative) -> std::optional<CName> {
            if (relative.extension() != ".res")
                return {};
            auto text = relative.generic_string();
            return CName{text, text};
        };
        auto load = [&](const std::filesystem::path& path) {
            ++loads;
            std::ifstream in(path);
            int number;
            if (!(in >> number))
                throw std::runtime_error("bad resource");
            return std::make_unique<int>(number);
        };
        StaticResourceList<int, CTag> list({"files", "Files"});
        auto ids = discover_directory(list, root, name, load, true);
        LO6RS_TEST_CHECK(ids == std::vector<std::int32_t>({0, 1, 2}) && loads == 0);
        LO6RS_TEST_CHECK(list.findId("a.res") == 0 && list.findId("sub/b.res") == 1 &&
                         list.findId("z.res") == 2);
        LO6RS_TEST_CHECK(!list.resident(0) && !list.resident(1) && !list.resident(2));
        list.seal();
        LO6RS_TEST_CHECK(list.get(1) == 2 && loads == 1);
        LO6RS_TEST_CHECK(list.purge() == 1);
        LO6RS_TEST_CHECK(list.get(1) == 2 && loads == 2);
        LO6RS_TEST_THROWS(discover_directory(list, root, name, load, true));
        DynamicResourceList<int, CTag> flat({"flat", "Flat"});
        LO6RS_TEST_CHECK(discover_directory(flat, root, name, load).size() == 2 && loads == 2);
        LO6RS_TEST_THROWS(discover_directory(flat, root, name, load));
        LO6RS_TEST_CHECK(flat.size() == 2);
        DynamicResourceList<int, CTag> canonical({"canonical", "Canonical"});
        auto canonical_name =
            [](const std::filesystem::path& relative) -> std::optional<std::string> {
            if (relative.extension() != ".res")
                return {};
            return "Art/" + relative.generic_string();
        };
        auto canonical_ids = discover_directory(canonical, root, canonical_name, load, true);
        LO6RS_TEST_CHECK(canonical_ids.size() == 3 && loads == 2);
        const auto canonical_id = canonical.findCanonicalId("Art/sub/b.res");
        LO6RS_TEST_THROWS(canonical.findCanonicalId("art/sub/b.res"));
        LO6RS_TEST_THROWS(discover_directory(canonical, root, canonical_name, load, true));
        canonical.erase(canonical_id);
        auto only_b = [](const std::filesystem::path& relative) -> std::optional<std::string> {
            if (relative.generic_string() == "sub/b.res")
                return "Art/sub/b.res";
            return {};
        };
        LO6RS_TEST_CHECK(discover_directory(canonical, root, only_b, load, true) ==
                         std::vector<std::int32_t>{canonical_id});
        LO6RS_TEST_CHECK(canonical.extent() == 3 && !canonical.resident(canonical_id) &&
                         loads == 2);
        DynamicResourceList<int, CTag> duplicate({"duplicates", "Duplicates"});
        auto collision = [](const std::filesystem::path&) -> std::optional<CName> {
            return CName{"same", "Same"};
        };
        LO6RS_TEST_THROWS(discover_directory(duplicate, root, collision, load, true));
        LO6RS_TEST_CHECK(duplicate.size() == 0 && loads == 2);
        auto human_collision = [](const std::filesystem::path& path) -> std::optional<CName> {
            return CName{path.generic_string(), "Same"};
        };
        LO6RS_TEST_THROWS(discover_directory(duplicate, root, human_collision, load, true));
        LO6RS_TEST_CHECK(duplicate.size() == 0);
        auto invalid = [](const std::filesystem::path&) -> std::optional<CName> {
            CName n{"valid", "Valid"};
            n.m_human.clear();
            return n;
        };
        LO6RS_TEST_THROWS(discover_directory(duplicate, root, invalid, load));
        LO6RS_TEST_CHECK(duplicate.size() == 0);
        // Move-only decoder state is shared by all lazy loader closures.
        DynamicResourceList<int, CTag> move_only({"move-only", "Move only"});
        auto decoder = [n = std::make_unique<int>(0)](const std::filesystem::path&) mutable {
            return std::make_unique<int>(++*n);
        };
        LO6RS_TEST_CHECK(discover_directory(move_only, root, name, std::move(decoder)).size() == 2);
        LO6RS_TEST_CHECK(move_only.get(0) == 1 && move_only.get(1) == 2);
        LO6RS_TEST_THROWS(discover_directory(duplicate, root / "missing", name, load));
        LO6RS_TEST_THROWS(discover_directory(duplicate, root / "a.res", name, load));
        LO6RS_TEST_CHECK(duplicate.size() == 0);
        // File removal after discovery is a load failure, not an identity change.
        std::filesystem::remove(root / "z.res");
        LO6RS_TEST_THROWS(flat.get(flat.findId("z.res")));
        LO6RS_TEST_CHECK(!flat.resident(flat.findId("z.res")) && flat.size() == 2);
        // Resource provenance can be attached to an application file loader.
        using namespace lo6rs::localization;
        DynamicResourceList<CLocalizedString, CTag> strings({"localized", "Localized"});
        auto text_root = root / "sub";
        auto name_text = [](const std::filesystem::path& path) -> std::optional<CName> {
            auto key = path.generic_string();
            return CName{key, key};
        };
        discover_directory(strings, text_root, name_text, [&](const std::filesystem::path& path) {
            CResourceOrigin origin("sub/" + path.filename().generic_string());
            std::ifstream input(path);
            std::string value;
            if (!(input >> value))
                throw std::runtime_error("missing source string");
            return std::make_unique<CLocalizedString>(value, "resource");
        });
        LO6RS_TEST_THROWS(extraction_catalog().resource("sub/b.res"));
        LO6RS_TEST_CHECK(!strings.resident(0) && strings.count(0) == 0);
        strings.preload(0);
        LO6RS_TEST_CHECK(extraction_catalog().resource("sub/b.res").contains(strings.get(0)));
        LO6RS_TEST_CHECK(strings.count(0) == 0);
        LO6RS_TEST_CHECK(strings.purge() == 1);
        std::cout << "filesystem discovery PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
