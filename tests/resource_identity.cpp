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
    using dependencies = Dependencies<>;
};
using Catalog = DynamicResourceList<int, Tag>;
Catalog* current = nullptr;
Catalog& catalog() {
    return *current;
}
using Ref = ResourceIndex<catalog, true>;
struct Model : CObject {
    Ref resource;
    void set(int i) {
        LO6RS_SET_RESOURCE(resource, i);
    }
    LO6RS_DECLARE_CLASS(Model, CObject);
};
LO6RS_BEGIN_CLASS(Model, "Identity Model") LO6RS_RESOURCE_PROPERTY(resource, "Resource");
LO6RS_END_CLASS()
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
            model.set(renamed);
            original.erase(old);
            CHECK(original.deleted(old) && model.resource.index() == renamed);
            THROWS(original.find_id("original"));
            THROWS(original.find_id("Original", true));
        }
        // Simulate a new execution where discovery order and local indices change.
        {
            Catalog reopened({"catalog", "Catalog"});
            current = &reopened;
            reopened.append({"other", "Other"}, load);
            auto original = reopened.append({"original", "Original"}, load);
            CHECK(original == 1);
            std::size_t n = 0;
            for (auto f : formats()) {
                Model model;
                std::istringstream s(files[n++]);
                read_object(s, model, *f);
                CHECK(model.resource.index() == original &&
                      model.resource.name().programmatic == "original" &&
                      reopened.count(original) == 1 && loads == 0);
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
