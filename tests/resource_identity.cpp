#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::resources;
using namespace lo6rs::serialization;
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
using Catalog = DynamicResourceList<int, Tag>;
Catalog* current = nullptr;
Catalog& catalog() {
    return *current;
}
using Ref = CResourceIndex<catalog, true>;
struct Model : CObject {
    Ref resource;
    void set(int i) {
        LO6RS_SET_RESOURCE(resource, i);
    }
    LO6RS_DECLARE_CLASS(Model, CObject);
};
LO6RS_BEGIN_CLASS(Model, "Identity Model") LO6RS_RESOURCE_PROPERTY(resource, "Resource");
LO6RS_END_CLASS()
template <class F> void check_canonical_codec(int index) {
    Ref ref(index);
    std::ostringstream bytes, expected, legacy;
    CCodec<Ref, F>::write(bytes, ref, {});
    CCodec<std::string, F>::write(expected, "Original", {});
    CHECK(bytes.str() == expected.str());
    CCodec<std::string, F>::write(legacy, F::human_readable ? "Original" : "original", {});
    std::istringstream input(legacy.str());
    if constexpr (!F::human_readable) {
        THROWS((CCodec<Ref, F>::read(input, {})));
        input.clear();
        input.seekg(0);
    }
    CContext migration;
    migration.legacy_resource_name_domain = true;
    CHECK((CCodec<Ref, F>::read(input, migration)).index() == index);
    std::ostringstream old_output;
    CCodec<Ref, F>::write(old_output, ref, migration);
    CHECK(old_output.str() == legacy.str());
}
int main() {
    try {
        std::vector<std::string> files;
        int loads = 0;
        auto load = [&] {
            ++loads;
            return std::make_unique<int>(1);
        };
        {
            Catalog original({"catalog", "Catalog"});
            current = &original;
            auto old = original.append({"original", "Original"}, load);
            original.append({"other", "Other"}, load);
            Model model;
            model.set(old);
            CHECK(original.count(old) == 1);
            check_canonical_codec<CText>(old);
            check_canonical_codec<CBinary>(old);
            check_canonical_codec<CWire>(old);
            for (auto f : formats()) {
                std::stringstream s;
                write_object(s, model, *f);
                files.push_back(s.str());
            }
            // A different name means a new entry, not mutation of the old identity.
            auto renamed = original.append({"replacement", "Replacement"}, load);
            CHECK(renamed != old && model.resource.index() == old &&
                  original.item_name(old).programmatic == "original");
            THROWS(original.erase(old));
            {
                editor::CSession edit;
                edit.select(model);
                edit.choose_list_item("resource", renamed);
                THROWS(original.erase(old)); // undo retains the former value
                CHECK(edit.undo() && model.resource.index() == old);
                CHECK(edit.redo() && model.resource.index() == renamed);
                THROWS(original.erase(old));
                edit.clear_history();
            }
            original.erase(old);
            CHECK(original.deleted(old) && model.resource.index() == renamed);
            THROWS(original.find_id("original"));
            THROWS(original.find_id("Original", true));
            const auto extent = original.extent();
            auto revived =
                original.append({"new_alias", "Original"}, [] { return std::make_unique<int>(7); });
            CHECK(revived == old && original.extent() == extent);
            CHECK(original.valid_id(old) && original.count(old) == 0 && !original.resident(old));
            CHECK(original.find_id("Original", true) == old);
            CHECK(original.find_id("new_alias") == old);
            THROWS(original.find_id("original"));
            THROWS(original.append({"different", "Original"}, load));
            {
                Ref reference(old);
                THROWS(original.erase(old));
                CHECK(*reference == 7);
            }
            original.erase(old);
            CHECK(!original.resident(old));
            THROWS(original.append({"other", "Original"}, load));
            CHECK(original.deleted(old) && original.extent() == extent);
            THROWS(original.append({"new_alias", "Original"}, {}));
            CHECK(original.deleted(old));
            auto distinct = original.append({"new_alias", "Different"}, load);
            CHECK(distinct != old && original.extent() == extent + 1);
            CHECK(original.append({"revived", "Original"}, load) == old);
            for (int i = 0; i < 100; ++i) {
                original.erase(old);
                CHECK(original.append({"revived", "Original"}, load) == old);
            }
            CHECK(original.extent() == extent + 1 && loads == 0);
            auto file = original.append_named("art/GreenGrass.tga", load);
            CHECK(original.find_canonical_id("art/GreenGrass.tga") == file);
            THROWS(original.find_canonical_id("Art/Green Grass.tga"));
            original.erase(file);
            CHECK(original.append_named("art/GreenGrass.tga", load) == file);
        }
        // Simulate a new execution where discovery order and local indices change.
        {
            Catalog reopened({"catalog", "Catalog"});
            current = &reopened;
            reopened.append({"other", "Other"}, load);
            auto original = reopened.append({"other_alias", "Original"}, load);
            CHECK(original == 1);
            std::size_t n = 0;
            for (auto f : formats()) {
                Model model;
                std::istringstream s(files[n++]);
                read_object(s, model, *f);
                CHECK(model.resource.index() == original &&
                      model.resource.name().human == "Original" && reopened.count(original) == 1 &&
                      loads == 0);
            }
            CHECK(reopened.count(original) == 0);
            reopened.erase(original);
            n = 0;
            for (auto f : formats()) {
                Model model;
                std::istringstream s(files[n++]);
                THROWS(read_object(s, model, *f));
                CHECK(!model.resource && loads == 0);
            }
        }
        current = nullptr;
        CHECK(loads == 0);
        std::cout << "resource name identity PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
