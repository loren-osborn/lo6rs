#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::resources;
using namespace lo6rs::localization;
namespace example {
struct ImageTag {
    using dependencies = Dependencies<>;
};
using Images = StaticResourceList<std::string, ImageTag>;
Images& images() {
    static Images list({"example.images", "Images"});
    return list;
}
struct ModelTag {
    using dependencies = Dependencies<ImageTag>;
};
struct CModel {
    ResourceIndex<images, false, ModelTag> texture;
};
using Models = DynamicResourceList<CModel, ModelTag>;
Models& models() {
    static Models list({"example.models", "Models"});
    return list;
}
using ModelRef = ResourceIndex<models>;
class CCharacter : public CObject {
    ModelRef model;
    LocalizedString title{"Clown", "character name"};
    // Preflight here; after making changes, this callback must not throw.
    void on_model_changing(const ModelRef&, int, int next) {
        (void)models().item_name(next);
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
    const LocalizedString& display_name() const {
        return title;
    }
    LO6RS_DECLARE_CLASS(CCharacter, CObject);
};
struct Level : CObject {
    std::vector<std::shared_ptr<CCharacter>> characters;
    LO6RS_DECLARE_CLASS(Level, CObject);
};
} // namespace example
LO6RS_DEFINE_UNKNOWN_OBJECT(example::CCharacter, UnknownCharacter, "Unknown Character")
LO6RS_BEGIN_CLASS(example::CCharacter, "Character")
LO6RS_RESOURCE_PROPERTY(model, "Model");
LO6RS_PROPERTY(title, "Title", value_type<LocalizedString>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(example::Level, "Level")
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
        image.append({"none", "!None"},
                     [] { return std::make_unique<std::string>("empty pixels"); });
        image.seal();
        auto& model = models();
        model.append({"none", "!None"}, [] { return std::make_unique<CModel>(); });
        auto clown = model.append({"clown", "Clown"}, [] { return std::make_unique<CModel>(); });
        model.seal();
        MasterResourceList master(model, image, class_list());
        LanguagePack language;
        language.add(LocalizedString("Clown", "character name"), "Clown (localized)");
        select_language(&language);
        {
            Level level;
            auto character = std::make_shared<CCharacter>();
            level.characters = {character, character};
            character->set_model(clown);
            if (model.count(clown) != 1 || model.resident(clown) || image.resident(0))
                return 1;
            std::stringstream stream;
            write_graph(stream, level, format<Text>());
            std::cout << stream.str();
            auto graph = read_graph(stream, format<Text>());
            auto& restored = dynamic_cast<Level&>(graph.root());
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
