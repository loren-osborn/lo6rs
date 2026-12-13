#include <lo6rs/lo6rs.hpp>
#include <iostream>

namespace lo6rs_test_resource_identity {

using namespace lo6rs;
using namespace lo6rs::resources;
using namespace lo6rs::serialization;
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
LO6RS_BEGIN_CLASS_NAMED(CModel, "Model", "Identity Model")
LO6RS_RESOURCE_PROPERTY_NAMED(m_resource, "resource", "Resource");
LO6RS_END_CLASS()
template <class F> void check_canonical_codec(int index) {
    Ref ref(index);
    std::ostringstream bytes, expected, legacy;
    CCodec<Ref, F>::write(bytes, ref, {});
    CCodec<std::string, F>::write(expected, "Original", {});
    LO6RS_TEST_CHECK(bytes.str() == expected.str());
    CCodec<std::string, F>::write(legacy, F::HUMAN_READABLE ? "Original" : "original", {});
    std::istringstream input(legacy.str());
    if constexpr (!F::HUMAN_READABLE) {
        LO6RS_TEST_THROWS((CCodec<Ref, F>::read(input, {})));
        input.clear();
        input.seekg(0);
    }
    CContext migration;
    migration.policy().m_bLegacyResourceNameDomain = true;
    LO6RS_TEST_CHECK((CCodec<Ref, F>::read(input, migration)).index() == index);
    std::ostringstream old_output;
    CCodec<Ref, F>::write(old_output, ref, migration);
    LO6RS_TEST_CHECK(old_output.str() == legacy.str());
}
int run() {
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
            LO6RS_TEST_CHECK(original.count(old) == 1);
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
            LO6RS_TEST_CHECK(renamed != old && model.m_resource.index() == old &&
                             original.itemName(old).m_programmatic == "original");
            LO6RS_TEST_THROWS(original.erase(old));
            {
                editor::CSession edit;
                edit.select(model);
                edit.chooseListItem("resource", renamed);
                LO6RS_TEST_THROWS(original.erase(old)); // undo retains the former value
                LO6RS_TEST_CHECK(edit.undo() && model.m_resource.index() == old);
                LO6RS_TEST_CHECK(edit.redo() && model.m_resource.index() == renamed);
                LO6RS_TEST_THROWS(original.erase(old));
                edit.clearHistory();
            }
            original.erase(old);
            LO6RS_TEST_CHECK(original.deleted(old) && model.m_resource.index() == renamed);
            LO6RS_TEST_THROWS(original.findId("original"));
            LO6RS_TEST_THROWS(original.findId("Original", true));
            const auto extent = original.extent();
            auto revived =
                original.append({"new_alias", "Original"}, [] { return std::make_unique<int>(7); });
            LO6RS_TEST_CHECK(revived == old && original.extent() == extent);
            LO6RS_TEST_CHECK(original.validId(old) && original.count(old) == 0 &&
                             !original.resident(old));
            LO6RS_TEST_CHECK(original.findId("Original", true) == old);
            LO6RS_TEST_CHECK(original.findId("new_alias") == old);
            LO6RS_TEST_THROWS(original.findId("original"));
            LO6RS_TEST_THROWS(original.append({"different", "Original"}, load));
            {
                Ref reference(old);
                LO6RS_TEST_THROWS(original.erase(old));
                LO6RS_TEST_CHECK(*reference == 7);
            }
            original.erase(old);
            LO6RS_TEST_CHECK(!original.resident(old));
            LO6RS_TEST_THROWS(original.append({"other", "Original"}, load));
            LO6RS_TEST_CHECK(original.deleted(old) && original.extent() == extent);
            LO6RS_TEST_THROWS(original.append({"new_alias", "Original"}, {}));
            LO6RS_TEST_CHECK(original.deleted(old));
            auto distinct = original.append({"new_alias", "Different"}, load);
            LO6RS_TEST_CHECK(distinct != old && original.extent() == extent + 1);
            LO6RS_TEST_CHECK(original.append({"revived", "Original"}, load) == old);
            for (int i = 0; i < 100; ++i) {
                original.erase(old);
                LO6RS_TEST_CHECK(original.append({"revived", "Original"}, load) == old);
            }
            LO6RS_TEST_CHECK(original.extent() == extent + 1 && loads == 0);
            auto file = original.appendNamed("art/GreenGrass.tga", load);
            LO6RS_TEST_CHECK(original.findCanonicalId("art/GreenGrass.tga") == file);
            LO6RS_TEST_THROWS(original.findCanonicalId("Art/Green Grass.tga"));
            original.erase(file);
            LO6RS_TEST_CHECK(original.appendNamed("art/GreenGrass.tga", load) == file);
        }
        // Simulate a new execution where discovery order and local indices change.
        {
            Catalog reopened({"catalog", "Catalog"});
            g_pCurrent = &reopened;
            reopened.append({"other", "Other"}, load);
            auto original = reopened.append({"other_alias", "Original"}, load);
            LO6RS_TEST_CHECK(original == 1);
            std::size_t n = 0;
            for (auto f_ptr : formats()) {
                CModel model;
                std::istringstream s(files[n++]);
                read_object(s, model, *f_ptr);
                LO6RS_TEST_CHECK(model.m_resource.index() == original &&
                                 model.m_resource.name().m_human == "Original" &&
                                 reopened.count(original) == 1 && loads == 0);
            }
            LO6RS_TEST_CHECK(reopened.count(original) == 0);
            reopened.erase(original);
            n = 0;
            for (auto f_ptr : formats()) {
                CModel model;
                std::istringstream s(files[n++]);
                LO6RS_TEST_THROWS(read_object(s, model, *f_ptr));
                LO6RS_TEST_CHECK(!model.m_resource && loads == 0);
            }
        }
        g_pCurrent = nullptr;
        LO6RS_TEST_CHECK(loads == 0);
        std::cout << "resource name identity PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_resource_identity

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_resource_identity::run();
}
#endif
