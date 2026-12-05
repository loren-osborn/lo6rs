#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::resources;
using namespace lo6rs::localization;
namespace example {
struct CImageTag {
    using dependencies = CDependencies<>;
};
using Images = StaticResourceList<std::string, CImageTag>;
Images& images() {
    static Images list({"example.images", "Images"});
    return list;
}
struct CModelTag {
    using dependencies = CDependencies<CImageTag>;
};
struct CModel {
    CResourceIndex<images, false, CModelTag> texture;
};
using Models = DynamicResourceList<CModel, CModelTag>;
Models& models() {
    static Models list({"example.models", "Models"});
    return list;
}
using ModelRef = CResourceIndex<models>;
class CCharacter : public CObject {
    ModelRef model;
    CLocalizedString title{"Clown", "character name"};
    // Preflight here; after making changes, this callback must not throw.
    void on_model_changing(const ModelRef&, int, int next) {
        (void)models().itemName(next);
    }

public:
    void set_model(int index) {
        LO6RS_SET_RESOURCE(model, index);
    }
    int model_index() const {
        return model.index();
    }
    const std::string& texture() const {
        return *model->texture;
    }
    const CLocalizedString& display_name() const {
        return title;
    }
    LO6RS_DECLARE_CLASS(CCharacter, CObject);
};
struct CLevel : CObject {
    std::vector<std::shared_ptr<CCharacter>> characters;
    LO6RS_DECLARE_CLASS(CLevel, CObject);
};
} // namespace example
LO6RS_BEGIN_CLASS(example::CCharacter, "Character")
LO6RS_RESOURCE_PROPERTY(model, "Model");
LO6RS_PROPERTY(title, "Title", value_type<CLocalizedString>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(example::CLevel, "example::Level", "Level")
LO6RS_PROPERTY(
    characters, "Characters",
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
            level.characters = {character_ptr, character_ptr};
            character_ptr->set_model(clown);
            if (model.count(clown) != 1 || model.resident(clown) || image.resident(0))
                return 1;
            std::stringstream stream;
            write_graph(stream, level, format<CText>());
            std::cout << stream.str();
            auto graph = read_graph(stream, format<CText>());
            auto& restored = dynamic_cast<CLevel&>(graph.root());
            if (restored.characters.size() != 2 ||
                restored.characters[0] != restored.characters[1] || model.resident(clown))
                return 2;
            std::cout << "Translated display: " << translate(restored.characters[0]->display_name())
                      << '\n';
            std::cout << "Demand-loaded texture: " << restored.characters[0]->texture() << '\n';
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
