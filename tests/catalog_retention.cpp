#include <lo6rs/catalogs.hpp>
#include <iostream>
#include <random>

using namespace lo6rs;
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

struct CTextureTag {
    using dependencies = CDependencies<>;
};
using Textures = StaticResourceList<int, CTextureTag>;
Textures& textures() {
    static Textures list({"retention.textures", "Textures"});
    return list;
}
struct CModelTag {
    using dependencies = CDependencies<CTextureTag>;
};
using TextureRef = CResourceIndex<textures, false, CModelTag>;
struct CModel {
    std::vector<TextureRef> textures;
};
using Models = StaticResourceList<CModel, CModelTag>;
Models& models() {
    static Models list({"retention.models", "Models"});
    return list;
}
using ModelRef = CResourceIndex<models>;

int main() {
    try {
        auto& texture = textures();
        auto& model = models();
        constexpr int nt = 10, nm = 30;
        std::mt19937 rng(42);
        std::vector<std::vector<int>> edges(nm);
        std::vector<int> texture_loads(nt), model_loads(nm);
        for (int i = 0; i < nt; ++i)
            texture.append({std::to_string(i), std::to_string(i)}, [&, i] {
                ++texture_loads[i];
                return std::make_unique<int>(i);
            });
        for (int i = 0; i < nm; ++i) {
            for (int j = 0; j < nt; ++j)
                if (rng() % 4 == 0)
                    edges[i].push_back(j);
            model.append({std::to_string(i), std::to_string(i)}, [&, i] {
                ++model_loads[i];
                auto p = std::make_unique<CModel>();
                for (int j : edges[i]) {
                    p->textures.emplace_back(j);
                    CHECK(*p->textures.back() == j);
                }
                return p;
            });
        }
        texture.seal();
        model.seal();
        CMasterResourceList master(model, texture);
        std::vector<std::optional<ModelRef>> holds(nm);
        std::vector<bool> model_resident(nm), texture_resident(nt);
        std::vector<int> expected_model_loads(nm), expected_texture_loads(nt);
        auto counts = [&] {
            std::vector<unsigned> result(nt);
            for (int i = 0; i < nm; ++i)
                if (model_resident[i])
                    for (int j : edges[i])
                        ++result[j];
            return result;
        };
        auto verify = [&] {
            auto expected = counts();
            for (int i = 0; i < nm; ++i) {
                CHECK(model.count(i) == (holds[i] ? 1u : 0u));
                CHECK(model.resident(i) == model_resident[i]);
                CHECK(model_loads[i] == expected_model_loads[i]);
                CHECK(model.validId(i));
            }
            for (int j = 0; j < nt; ++j) {
                CHECK(texture.count(j) == expected[j]);
                CHECK(texture.resident(j) == texture_resident[j]);
                CHECK(texture_loads[j] == expected_texture_loads[j]);
                CHECK(texture.validId(j));
            }
        };
        auto purge = [&] {
            std::size_t removed = 0;
            for (int i = 0; i < nm; ++i)
                if (model_resident[i] && !holds[i]) {
                    model_resident[i] = false;
                    ++removed;
                }
            auto expected = counts();
            for (int j = 0; j < nt; ++j)
                if (texture_resident[j] && !expected[j]) {
                    texture_resident[j] = false;
                    ++removed;
                }
            CHECK(master.purge() == removed);
        };
        for (int step = 0; step < 1000; ++step) {
            int i = rng() % nm;
            switch (rng() % 4) {
            case 0:
                if (holds[i])
                    holds[i].reset();
                else
                    holds[i].emplace(i);
                break;
            case 1:
                if (holds[i]) {
                    if (!model_resident[i]) {
                        model_resident[i] = true;
                        ++expected_model_loads[i];
                        for (int j : edges[i])
                            if (!texture_resident[j]) {
                                texture_resident[j] = true;
                                ++expected_texture_loads[j];
                            }
                    }
                    CHECK(holds[i]->get().textures.size() == edges[i].size());
                }
                break;
            case 2:
                purge();
                break;
            case 3: {
                int j = rng() % nt;
                if (!texture_resident[j]) {
                    texture_resident[j] = true;
                    ++expected_texture_loads[j];
                }
                texture.preload(j);
            } break;
            }
            verify();
        }
        for (auto& hold : holds)
            hold.reset();
        purge();
        verify();
        CHECK(master.purge() == 0);
        THROWS(ModelRef(-1));
        THROWS(ModelRef(nm));
        THROWS(model.append({"late", "Late"}, [] { return std::make_unique<CModel>(); }));
        std::cout << "catalog retention model PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
