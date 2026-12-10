#include <lo6rs/metadata.hpp>
#include <lo6rs/catalogs.hpp>
#include <lo6rs/polygon.hpp>
#include <iostream>
using namespace lo6rs;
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
struct CSample : CObject {
    int m_health = 4;
    CPolygon<double> m_polygon;
    std::map<std::string, CPoint<float>> m_points;
    const CSample* m_pPeer = nullptr;
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CSample, CUnknownSample, "UnknownSample", "Unknown Sample")
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample")
LO6RS_PROPERTY_NAMED(m_health, "health", "Health", integer_type<int>(0, 10));
LO6RS_PROPERTY(m_polygon, "Polygon", object_type<CPolygon<double>>());
LO6RS_PROPERTY(m_points, "Points",
               (map_type<std::string, CPoint<float>>(string_type(), object_type<CPoint<float>>())));
LO6RS_PROPERTY_NAMED(m_pPeer, "peer", "Peer", object_pointer_type<const CSample>());
LO6RS_END_CLASS()
struct CCatalogTag {
    using Dependencies = resources::CDependencies<>;
};
using Catalog = resources::DynamicResourceList<int, CCatalogTag>;
Catalog& catalog() {
    static Catalog list({"metadata.catalog", "Metadata Catalog"});
    return list;
}
using Ref = resources::CResourceIndex<catalog>;
int main() {
    try {
        CSample a, b;
        a.m_pPeer = &b;
        editor::CSession s;
        s.bind("a", a);
        s.bind("b", std::as_const(b));
        s.select(a);
        s.follow("peer");
        LO6RS_TEST_CHECK(s.readOnly());
        LO6RS_TEST_CHECK(&s.inspect() == &b);
        LO6RS_TEST_THROWS(s.edit("health", 5));
        LO6RS_TEST_CHECK(s.back());
        LO6RS_TEST_CHECK(!s.readOnly());
        s.editText("peer", "\"b\"");
        LO6RS_TEST_CHECK(a.m_pPeer == &b);
        auto& list = catalog();
        int loads = 0;
        auto base = list.append({"base", "Base Resource"}, [&] {
            ++loads;
            return std::make_unique<int>(1);
        });
        auto child = list.append({"child", "Child Resource"}, [&] {
            ++loads;
            return std::make_unique<int>(2);
        });
        Ref retained(base);
        list.preload(child);
        CList<CPoint<std::int16_t>> point_list({"metadata.points", "Metadata points"},
                                               object_type<CPoint<std::int16_t>>());
        const auto published = [](std::string_view name) {
            for (auto class_ptr : class_registry())
                if (class_ptr->name().m_programmatic == name)
                    return true;
            return false;
        };
        LO6RS_TEST_CHECK(!published("lo6rs::CPolygon<double>"));
        LO6RS_TEST_CHECK(!published("lo6rs::CPoint<float>"));
        LO6RS_TEST_CHECK(!published("lo6rs::CPoint<std::int16_t>"));
        metadata::CSnapshot snapshot;
        const auto find_node = [](const metadata::CNode& parent, std::string_view name) {
            for (auto node_ptr : parent.m_children)
                if (node_ptr->m_programmatic == name)
                    return node_ptr;
            return static_cast<const metadata::CNode*>(nullptr);
        };
        const auto& classes = *snapshot.root().m_children.at(0);
        const auto* polygon_ptr = find_node(classes, "lo6rs::CPolygon<double>");
        const auto* vertex_ptr = find_node(classes, "lo6rs::CPoint<double>");
        const auto* mapped_ptr = find_node(classes, "lo6rs::CPoint<float>");
        const auto* listed_ptr = find_node(classes, "lo6rs::CPoint<std::int16_t>");
        LO6RS_TEST_CHECK(polygon_ptr && vertex_ptr && mapped_ptr && listed_ptr);
        const auto* sample_node_ptr = find_node(classes, "Sample");
        LO6RS_TEST_CHECK(sample_node_ptr);
        const auto* polygon_field_ptr = find_node(*sample_node_ptr, "m_polygon");
        LO6RS_TEST_CHECK(polygon_field_ptr &&
                         polygon_field_ptr->m_children.at(0)->m_references.at(0) == polygon_ptr);
        const auto* vertices_ptr = find_node(*polygon_ptr, "m_vertices");
        LO6RS_TEST_CHECK(vertices_ptr &&
                         vertices_ptr->m_children.at(0)->m_children.at(0)->m_references.at(0) ==
                             vertex_ptr);
        const auto* points_ptr = find_node(*sample_node_ptr, "m_points");
        LO6RS_TEST_CHECK(points_ptr);
        const auto* mapped_type_ptr = find_node(*points_ptr->m_children.at(0), "mapped");
        LO6RS_TEST_CHECK(mapped_type_ptr &&
                         mapped_type_ptr->m_children.at(0)->m_references.at(0) == mapped_ptr);
        const auto* list_node_ptr = find_node(*snapshot.root().m_children.at(1), "metadata.points");
        LO6RS_TEST_CHECK(list_node_ptr &&
                         list_node_ptr->m_children.at(0)->m_references.at(0) == listed_ptr);

        editor::CSession m;
        snapshot.attach(m);
        LO6RS_TEST_CHECK(m.readOnly());
        LO6RS_TEST_CHECK(&m.inspect() == &snapshot.root());
        LO6RS_TEST_CHECK(m.text("human").find("LO6RS Metadata") != std::string::npos);
        LO6RS_TEST_CHECK(snapshot.root().m_children.size() == 3);
        LO6RS_TEST_CHECK(loads == 1 && list.count(base) == 1 && !list.resident(base) &&
                         list.count(child) == 0 && list.resident(child));
        const metadata::CNode* resource_nodes_ptr = nullptr;
        for (auto node_ptr : snapshot.root().m_children.at(1)->m_children)
            if (node_ptr->m_programmatic == "metadata.catalog")
                resource_nodes_ptr = node_ptr;
        LO6RS_TEST_CHECK(resource_nodes_ptr && resource_nodes_ptr->m_kind == "list");
        const metadata::CNode* base_node_ptr = nullptr;
        const metadata::CNode* child_node_ptr = nullptr;
        for (auto node_ptr : resource_nodes_ptr->m_children) {
            if (node_ptr->m_programmatic == "base")
                base_node_ptr = node_ptr;
            if (node_ptr->m_programmatic == "child")
                child_node_ptr = node_ptr;
        }
        LO6RS_TEST_CHECK(base_node_ptr && child_node_ptr);
        LO6RS_TEST_CHECK(base_node_ptr->m_details ==
                         std::vector<std::string>({"index: 0", "retain count: 1", "not resident"}));
        LO6RS_TEST_CHECK(child_node_ptr->m_details ==
                         std::vector<std::string>({"index: 1", "retain count: 0", "resident"}));
        LO6RS_TEST_CHECK(list.purge() == 1);
        metadata::CSnapshot refreshed;
        const metadata::CNode* refreshed_child_ptr = nullptr;
        for (auto node_ptr : refreshed.root().m_children.at(1)->m_children)
            if (node_ptr->m_programmatic == "metadata.catalog")
                for (auto q_ptr : node_ptr->m_children)
                    if (q_ptr->m_programmatic == "child")
                        refreshed_child_ptr = q_ptr;
        LO6RS_TEST_CHECK(
            refreshed_child_ptr && refreshed_child_ptr->m_details.back() == "not resident" &&
            child_node_ptr->m_details.back() == "resident" && loads == 1 && list.count(base) == 1);
        auto* classes_ptr = snapshot.root().m_children.at(0);
        const metadata::CNode* sample_ptr = nullptr;
        for (auto node_ptr : classes_ptr->m_children)
            if (node_ptr->m_programmatic == "Sample")
                sample_ptr = node_ptr;
        LO6RS_TEST_CHECK(sample_ptr);
        LO6RS_TEST_CHECK(sample_ptr->m_children.size() >= 2);
        const metadata::CNode* peer_ptr = nullptr;
        for (auto node_ptr : sample_ptr->m_children)
            if (node_ptr->m_programmatic == "peer")
                peer_ptr = node_ptr;
        LO6RS_TEST_CHECK(peer_ptr && peer_ptr->m_children.size() == 1);
        LO6RS_TEST_CHECK(peer_ptr->m_children[0]->m_references.at(0) == sample_ptr);
        m.followPath("children", {0});
        LO6RS_TEST_CHECK(&m.inspect() == classes_ptr);
        LO6RS_TEST_CHECK(m.back());
        LO6RS_TEST_THROWS(m.edit("human", std::string("modified")));
        editor::CCommandModel command(m);
        LO6RS_TEST_CHECK(!command.rows().empty());
        LO6RS_TEST_CHECK(command.execute("set human \"changed\"").m_message.find("Error") !=
                         std::string::npos);
        std::cout << "metadata: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
