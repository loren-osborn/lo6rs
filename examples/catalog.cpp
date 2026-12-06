#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::resources;
using namespace lo6rs::localization;
namespace example {
struct CImageTag {
    using Dependencies = CDependencies<>;
};
using Images = StaticResourceList<std::string, CImageTag>;
Images& images() {
    static Images list({"example.images", "Images"});
    return list;
}
struct CModelTag {
    using Dependencies = CDependencies<CImageTag>;
};
struct CModel {
    CResourceIndex<images, false, CModelTag> m_texture;
};
using Models = DynamicResourceList<CModel, CModelTag>;
Models& models() {
    static Models list({"example.models", "Models"});
    return list;
}
using ModelRef = CResourceIndex<models>;
class CCharacter : public CObject {
    ModelRef m_model;
    CLocalizedString m_title{"Clown", "character name"};
    // Preflight here; after making changes, this callback must not throw.
    void onModelChanging(const ModelRef&, int, int next) {
        (void)models().itemName(next);
    }

public:
    void setModel(int index) {
        LO6RS_SET_RESOURCE_WITH_CALLBACK(m_model, index, onModelChanging);
    }
    int modelIndex() const {
        return m_model.index();
    }
    const std::string& texture() const {
        return *m_model->m_texture;
    }
    const CLocalizedString& displayName() const {
        return m_title;
    }
    LO6RS_DECLARE_CLASS(CCharacter, CObject);
};
struct CLevel : CObject {
    std::vector<std::shared_ptr<CCharacter>> m_characters;
    LO6RS_DECLARE_CLASS(CLevel, CObject);
};
} // namespace example
LO6RS_BEGIN_CLASS_NAMED(example::CCharacter, "example::CCharacter", "Character")
LO6RS_RESOURCE_PROPERTY_NAMED_WITH_CALLBACK(m_model, "model", "Model", onModelChanging);
LO6RS_PROPERTY_NAMED(m_title, "title", "Title", value_type<CLocalizedString>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(example::CLevel, "example::Level", "Level")
LO6RS_PROPERTY_NAMED(
    m_characters, "characters", "Characters",
    sequence_type<std::shared_ptr<example::CCharacter>>(shared_object_type<example::CCharacter>()));
LO6RS_END_CLASS()
int main() {
    try {
        using namespace example;
        using namespace serialization;
        // Catalog discovery: names and IDs exist before any CCharacter is created.
        auto& image = images();
        image.appendNamed("!None", [] { return std::make_unique<std::string>("empty pixels"); });
        image.seal();
        auto& model = models();
        model.appendNamed("!None", [] { return std::make_unique<CModel>(); });
        auto clown = model.appendNamed("Clown", [] { return std::make_unique<CModel>(); });
        model.seal();
        CMasterResourceList master(model, image, class_list());
        CLanguagePack language;
        language.add(CLocalizedString("Clown", "character name"), "Clown (localized)");
        select_language(&language);
        {
            CLevel level;
            auto character_ptr = std::make_shared<CCharacter>();
            level.m_characters = {character_ptr, character_ptr};
            character_ptr->setModel(clown);
            if (model.count(clown) != 1 || model.resident(clown) || image.resident(0))
                return 1;
            std::stringstream stream;
            write_graph(stream, level, format<CText>());
            std::cout << stream.str();
            auto graph = read_graph(stream, format<CText>());
            auto& restored = dynamic_cast<CLevel&>(graph.root());
            if (restored.m_characters.size() != 2 ||
                restored.m_characters[0] != restored.m_characters[1] || model.resident(clown))
                return 2;
            std::cout << "Translated display: " << translate(restored.m_characters[0]->displayName())
                      << '\n';
            std::cout << "Demand-loaded texture: " << restored.m_characters[0]->texture() << '\n';
            if (!model.resident(clown) || !image.resident(0) || master.purge() != 0)
                return 3;
        }
        if (master.purge() != 2 || model.resident(clown) || image.resident(0))
            return 4;
        select_language(nullptr);
        std::cout << "Catalog demonstration: PASS\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
