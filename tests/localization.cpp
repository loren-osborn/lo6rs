#include <lo6rs/lo6rs.hpp>
#include <iostream>
#include "temp_directory.hpp"
using namespace lo6rs;
using namespace lo6rs::localization;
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
static const CLocalizedString built_in{"Play", "button"};
struct CMenu : CObject {
    CLocalizedString m_label{"Play", "button"};
    LO6RS_DECLARE_CLASS(CMenu, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CMenu, "Menu", "Menu") LO6RS_PROPERTY_NAMED(m_label, "label", "Label", value_type<CLocalizedString>());
LO6RS_END_CLASS()
int main() {
    try {
        CLocalizedString noun{"Play", "noun"}, verb{"Play", "button"}, plain{"Play"},
            empty_context{"Play", ""};
        CLanguagePack pack;
        pack.add(verb, "Jouer");
        pack.add(noun, "Pièce");
        pack.add(empty_context, "Context Empty");
        CHECK(pack.translate(noun) == "Pièce" && pack.translate(verb) == "Jouer" &&
              pack.translate(plain) == "Play");
        CHECK(pack.translate(empty_context) == "Context Empty");
        THROWS(pack.add(verb, "duplicate"));
        for (auto f_ptr : formats()) {
            std::stringstream file;
            pack.write(file, *f_ptr);
            CLanguagePack loaded;
            loaded.read(file, *f_ptr);
            CHECK(loaded.translate(noun) == "Pièce" && loaded.translate(plain) == "Play");
            CMenu m;
            std::stringstream before, after;
            write_object(before, m, *f_ptr);
            select_language(&loaded);
            CHECK(translate(m.m_label) == "Jouer");
            write_object(after, m, *f_ptr);
            CHECK(before.str() == after.str());
            CMenu result;
            read_object(after, result, *f_ptr);
            CHECK(result.m_label == verb);
            select_language(nullptr);
            CHECK(translate(m.m_label) == "Play");
        }
        auto& catalog = extraction_catalog();
        CHECK(catalog.executable().contains(built_in));
        {
            CResourceOrigin origin("levels/test.map");
            CLocalizedString a{"Open", "door"};
            CLocalizedString b{"Open", "door"};
            CHECK(catalog.resource("levels/test.map").size() == 1);
            {
                CResourceOrigin nested("../other.map");
                CLocalizedString c{"Close"};
                CHECK(catalog.resource("../other.map").contains(c));
            }
            CLocalizedString d{"Exit"};
            CHECK(catalog.resource("levels/test.map").size() == 2);
        }
        std::stringstream malformed(
            "[ {\"Source\" = \"x\"; \"Context\" = []; \"Translation\" = \"y\";};");
        THROWS(pack.read(malformed, format<CText>()));
        CHECK(pack.translate(verb) == "Jouer");
        {
            CResourceOrigin origin("menus/loaded.menu");
            CMenu m;
            std::istringstream input(
                R"({"Label" = {"Source" = "New Game"; "Context" = true;};})"); // invalid context
                                                                               // must not yield a
                                                                               // new key
            THROWS(read_object(input, m, format<CText>()));
            std::stringstream data;
            CMenu source;
            source.m_label = CLocalizedString("Resume", "menu");
            write_object(data, source, format<CText>());
            read_object(data, m, format<CText>());
            CHECK(catalog.resource("menus/loaded.menu").contains(m.m_label));
        }
        auto files = catalog.sourceFiles();
        CHECK(files.contains("executable.l10n"));
        CHECK(files.size() >= 4);
        for (auto& [name, contents] : files) {
            CHECK(name.find('/') == std::string::npos && name.find("..") == std::string::npos &&
                  !contents.empty());
        }
        CTestDirectory temporary("lo6rs-localization-test");
        auto directory = temporary.path();
        catalog.writeFiles(directory);
        for (auto& [name, contents] : files) {
            std::ifstream in(directory / name, std::ios::binary);
            std::string actual((std::istreambuf_iterator<char>(in)), {});
            CHECK(actual == contents);
        }
        std::cout << "localization PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
