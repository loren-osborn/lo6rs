#include <lo6rs/lo6rs.hpp>
#include <iostream>
#include "temp_directory.hpp"
using namespace lo6rs;
using namespace lo6rs::localization;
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
static const CLocalizedString BUILT_IN{"Play", "button"};
struct CMenu : CObject {
    CLocalizedString m_label{"Play", "button"};
    LO6RS_DECLARE_CLASS(CMenu, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CMenu, "Menu", "Menu")
LO6RS_PROPERTY_NAMED(m_label, "label", "Label", value_type<CLocalizedString>());
LO6RS_END_CLASS()
int main() {
    try {
        CLocalizedString noun{"Play", "noun"}, verb{"Play", "button"}, plain{"Play"},
            empty_context{"Play", ""};
        CLanguagePack pack;
        pack.add(verb, "Jouer");
        pack.add(noun, "Pièce");
        pack.add(empty_context, "Context Empty");
        LO6RS_TEST_CHECK(pack.translate(noun) == "Pièce" && pack.translate(verb) == "Jouer" &&
                         pack.translate(plain) == "Play");
        LO6RS_TEST_CHECK(pack.translate(empty_context) == "Context Empty");
        LO6RS_TEST_THROWS(pack.add(verb, "duplicate"));
        for (auto f_ptr : formats()) {
            std::stringstream file;
            pack.write(file, *f_ptr);
            CLanguagePack loaded;
            loaded.read(file, *f_ptr);
            LO6RS_TEST_CHECK(loaded.translate(noun) == "Pièce" &&
                             loaded.translate(plain) == "Play");
            CMenu m;
            std::stringstream before, after;
            write_object(before, m, *f_ptr);
            select_language(&loaded);
            LO6RS_TEST_CHECK(translate(m.m_label) == "Jouer");
            write_object(after, m, *f_ptr);
            LO6RS_TEST_CHECK(before.str() == after.str());
            CMenu result;
            read_object(after, result, *f_ptr);
            LO6RS_TEST_CHECK(result.m_label == verb);
            select_language(nullptr);
            LO6RS_TEST_CHECK(translate(m.m_label) == "Play");
        }
        auto& catalog = extraction_catalog();
        LO6RS_TEST_CHECK(catalog.executable().contains(BUILT_IN));
        {
            CResourceOrigin origin("levels/test.map");
            CLocalizedString a{"Open", "door"};
            CLocalizedString b{"Open", "door"};
            LO6RS_TEST_CHECK(catalog.resource("levels/test.map").size() == 1);
            {
                CResourceOrigin nested("../other.map");
                CLocalizedString c{"Close"};
                LO6RS_TEST_CHECK(catalog.resource("../other.map").contains(c));
            }
            CLocalizedString d{"Exit"};
            LO6RS_TEST_CHECK(catalog.resource("levels/test.map").size() == 2);
        }
        std::stringstream malformed(
            "[ {\"Source\" = \"x\"; \"Context\" = []; \"Translation\" = \"y\";};");
        LO6RS_TEST_THROWS(pack.read(malformed, format<CText>()));
        LO6RS_TEST_CHECK(pack.translate(verb) == "Jouer");
        {
            CResourceOrigin origin("menus/loaded.menu");
            CMenu m;
            std::istringstream input(
                R"({"Label" = {"Source" = "New Game"; "Context" = true;};})"); // invalid context
                                                                               // must not yield a
                                                                               // new key
            LO6RS_TEST_THROWS(read_object(input, m, format<CText>()));
            std::stringstream data;
            CMenu source;
            source.m_label = CLocalizedString("Resume", "menu");
            write_object(data, source, format<CText>());
            read_object(data, m, format<CText>());
            LO6RS_TEST_CHECK(catalog.resource("menus/loaded.menu").contains(m.m_label));
        }
        auto files = catalog.sourceFiles();
        LO6RS_TEST_CHECK(files.contains("executable.l10n"));
        LO6RS_TEST_CHECK(files.size() >= 4);
        for (auto& [name, contents] : files) {
            LO6RS_TEST_CHECK(name.find('/') == std::string::npos &&
                             name.find("..") == std::string::npos && !contents.empty());
        }
        CTestDirectory temporary("lo6rs-localization-test");
        auto directory = temporary.path();
        catalog.writeFiles(directory);
        for (auto& [name, contents] : files) {
            std::ifstream in(directory / name, std::ios::binary);
            std::string actual((std::istreambuf_iterator<char>(in)), {});
            LO6RS_TEST_CHECK(actual == contents);
        }
        std::cout << "localization PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
