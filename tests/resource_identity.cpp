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
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        CHECK(caught_bool);                                                                        \
    } while (false)
struct CTag {
    using Dependencies = CDependencies<>;
};
using Catalog = DynamicResourceList<int, CTag>;
Catalog* g_pCurrent = nullptr;
Catalog& catalog() {
    return *g_pCurrent;
}
using Ref = CResourceIndex<catalog, true>;
struct CModel : CObject {
    Ref m_resource;
    void set(int i) {
        LO6RS_SET_RESOURCE(m_resource, i);
    }
    LO6RS_DECLARE_CLASS(CModel, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CModel, "Model", "Identity Model") LO6RS_RESOURCE_PROPERTY_NAMED(m_resource, "resource", "Resource");
LO6RS_END_CLASS()
template <class F> void check_canonical_codec(int index) {
    Ref ref(index);
    std::ostringstream bytes, expected, legacy;
    CCodec<Ref, F>::write(bytes, ref, {});
    CCodec<std::string, F>::write(expected, "Original", {});
    CHECK(bytes.str() == expected.str());
    CCodec<std::string, F>::write(legacy, F::HUMAN_READABLE ? "Original" : "original", {});
    std::istringstream input(legacy.str());
    if constexpr (!F::HUMAN_READABLE) {
        THROWS((CCodec<Ref, F>::read(input, {})));
        input.clear();
        input.seekg(0);
    }
    CContext migration;
    migration.m_bLegacyResourceNameDomain = true;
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
            g_pCurrent = &original;
            auto old = original.append({"original", "Original"}, load);
            original.append({"other", "Other"}, load);
            CModel model;
            model.set(old);
            CHECK(original.count(old) == 1);
            check_canonical_codec<CText>(old);
            check_canonical_codec<CBinary>(old);
            check_canonical_codec<CWire>(old);
            for (auto f_ptr : formats()) {
                std::stringstream s;
                write_object(s, model, *f_ptr);
                files.push_back(s.str());
            }
            // A different name means a new entry, not mutation of the old identity.
            auto renamed = original.append({"replacement", "Replacement"}, load);
            CHECK(renamed != old && model.m_resource.index() == old &&
                  original.itemName(old).m_programmatic == "original");
            THROWS(original.erase(old));
            {
                editor::CSession edit;
                edit.select(model);
                edit.chooseListItem("resource", renamed);
                THROWS(original.erase(old)); // undo retains the former value
                CHECK(edit.undo() && model.m_resource.index() == old);
                CHECK(edit.redo() && model.m_resource.index() == renamed);
                THROWS(original.erase(old));
                edit.clearHistory();
            }
            original.erase(old);
            CHECK(original.deleted(old) && model.m_resource.index() == renamed);
            THROWS(original.findId("original"));
            THROWS(original.findId("Original", true));
            const auto extent = original.extent();
            auto revived =
                original.append({"new_alias", "Original"}, [] { return std::make_unique<int>(7); });
            CHECK(revived == old && original.extent() == extent);
            CHECK(original.validId(old) && original.count(old) == 0 && !original.resident(old));
            CHECK(original.findId("Original", true) == old);
            CHECK(original.findId("new_alias") == old);
            THROWS(original.findId("original"));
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
            auto file = original.appendNamed("art/GreenGrass.tga", load);
            CHECK(original.findCanonicalId("art/GreenGrass.tga") == file);
            THROWS(original.findCanonicalId("Art/Green Grass.tga"));
            original.erase(file);
            CHECK(original.appendNamed("art/GreenGrass.tga", load) == file);
        }
        // Simulate a new execution where discovery order and local indices change.
        {
            Catalog reopened({"catalog", "Catalog"});
            g_pCurrent = &reopened;
            reopened.append({"other", "Other"}, load);
            auto original = reopened.append({"other_alias", "Original"}, load);
            CHECK(original == 1);
            std::size_t n = 0;
            for (auto f_ptr : formats()) {
                CModel model;
                std::istringstream s(files[n++]);
                read_object(s, model, *f_ptr);
                CHECK(model.m_resource.index() == original &&
                      model.m_resource.name().m_human == "Original" && reopened.count(original) == 1 &&
                      loads == 0);
            }
            CHECK(reopened.count(original) == 0);
            reopened.erase(original);
            n = 0;
            for (auto f_ptr : formats()) {
                CModel model;
                std::istringstream s(files[n++]);
                THROWS(read_object(s, model, *f_ptr));
                CHECK(!model.m_resource && loads == 0);
            }
        }
        g_pCurrent = nullptr;
        CHECK(loads == 0);
        std::cout << "resource name identity PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
