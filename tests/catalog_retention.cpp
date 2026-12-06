#include <lo6rs/catalogs.hpp>
#include <iostream>
#include <random>

using namespace lo6rs;
using namespace lo6rs::resources;
#define LO6RS_TEST_CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught_bool = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                         \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                                             \
    } while (false)

struct CTextureTag {
    using Dependencies = CDependencies<>;
};
using Textures = StaticResourceList<int, CTextureTag>;
Textures& textures() {
    static Textures list({"retention.textures", "Textures"});
    return list;
}
struct CModelTag {
    using Dependencies = CDependencies<CTextureTag>;
};
using TextureRef = CResourceIndex<textures, false, CModelTag>;
struct CModel {
    std::vector<TextureRef> m_textures;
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
        constexpr int NT = 10, NM = 30;
        std::mt19937 rng(42);
        std::vector<std::vector<int>> edges(NM);
        std::vector<int> texture_loads(NT), model_loads(NM);
        for (int i = 0; i < NT; ++i)
            texture.append({std::to_string(i), std::to_string(i)}, [&, i] {
                ++texture_loads[i];
                return std::make_unique<int>(i);
            });
        for (int i = 0; i < NM; ++i) {
            for (int j = 0; j < NT; ++j)
                if (rng() % 4 == 0)
                    edges[i].push_back(j);
            model.append({std::to_string(i), std::to_string(i)}, [&, i] {
                ++model_loads[i];
                auto p_ptr = std::make_unique<CModel>();
                for (int j : edges[i]) {
                    p_ptr->m_textures.emplace_back(j);
                    LO6RS_TEST_CHECK(*p_ptr->m_textures.back() == j);
                }
                return p_ptr;
            });
        }
        texture.seal();
        model.seal();
        CMasterResourceList master(model, texture);
        std::vector<std::optional<ModelRef>> holds(NM);
        std::vector<bool> model_resident(NM), texture_resident(NT);
        std::vector<int> expected_model_loads(NM), expected_texture_loads(NT);
        auto counts = [&] {
            std::vector<unsigned> result(NT);
            for (int i = 0; i < NM; ++i)
                if (model_resident[i])
                    for (int j : edges[i])
                        ++result[j];
            return result;
        };
        auto verify = [&] {
            auto expected = counts();
            for (int i = 0; i < NM; ++i) {
                LO6RS_TEST_CHECK(model.count(i) == (holds[i] ? 1u : 0u));
                LO6RS_TEST_CHECK(model.resident(i) == model_resident[i]);
                LO6RS_TEST_CHECK(model_loads[i] == expected_model_loads[i]);
                LO6RS_TEST_CHECK(model.validId(i));
            }
            for (int j = 0; j < NT; ++j) {
                LO6RS_TEST_CHECK(texture.count(j) == expected[j]);
                LO6RS_TEST_CHECK(texture.resident(j) == texture_resident[j]);
                LO6RS_TEST_CHECK(texture_loads[j] == expected_texture_loads[j]);
                LO6RS_TEST_CHECK(texture.validId(j));
            }
        };
        auto purge = [&] {
            std::size_t removed = 0;
            for (int i = 0; i < NM; ++i)
                if (model_resident[i] && !holds[i]) {
                    model_resident[i] = false;
                    ++removed;
                }
            auto expected = counts();
            for (int j = 0; j < NT; ++j)
                if (texture_resident[j] && !expected[j]) {
                    texture_resident[j] = false;
                    ++removed;
                }
            LO6RS_TEST_CHECK(master.purge() == removed);
        };
        for (int step = 0; step < 1000; ++step) {
            int i = rng() % NM;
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
                    LO6RS_TEST_CHECK(holds[i]->get().m_textures.size() == edges[i].size());
                }
                break;
            case 2:
                purge();
                break;
            case 3: {
                int j = rng() % NT;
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
        LO6RS_TEST_CHECK(master.purge() == 0);
        LO6RS_TEST_THROWS(ModelRef(-1));
        LO6RS_TEST_THROWS(ModelRef(NM));
        LO6RS_TEST_THROWS(model.append({"late", "Late"}, [] { return std::make_unique<CModel>(); }));
        std::cout << "catalog retention model PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
