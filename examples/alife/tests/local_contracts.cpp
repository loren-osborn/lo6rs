/** @file
 * @brief Allocation, recovery, custom codecs and local semantic contracts.
 */
#include "tests/contract_support.hpp"
#include "allocation_profile.hpp"

namespace alife {
void test_allocation_profile() {
    const auto before = allocation_profile::snapshot();
    auto* p = memory::allocate(128, 64);
    auto* zero = memory::allocate(0, alignof(int));
    const auto during = allocation_profile::snapshot();
    memory::deallocate(zero, 0, alignof(int));
    memory::deallocate(p, 128, 64);
    const auto after = allocation_profile::snapshot();
    require(during.m_allocations == before.m_allocations + 2 &&
                during.m_liveBytes == before.m_liveBytes + 128,
            "provider allocation accounting mismatch");
    require(
        after.m_deallocations == before.m_deallocations + 2 && after.m_liveBytes == before.m_liveBytes &&
            after.m_allocatedBytes == before.m_allocatedBytes + 128 &&
            after.m_freedBytes == before.m_freedBytes + 128 && after.m_peakBytes >= during.m_liveBytes,
        "provider deallocation accounting mismatch");
    {
        auto object = memory::make_shared<int>(42);
        std::pmr::vector<int> values(memory::resource());
        values.resize(100);
        require(allocation_profile::snapshot().m_liveBytes > after.m_liveBytes,
                "shared/PMR allocations missing");
    }
    require(allocation_profile::snapshot().m_liveBytes == after.m_liveBytes,
            "shared/PMR accounting not balanced");
}
void test_local_contracts() {
    test_allocation_profile();
    const auto ordinary_context = context();
    const auto canonical_context = context(true);
    require(ordinary_context.m_objectIdentity == ObjectIdentityEncoding::ADDRESS32 &&
                canonical_context.m_objectIdentity == ObjectIdentityEncoding::SEQUENTIAL &&
                ordinary_context.m_maxCollection == 8192 &&
                ordinary_context.m_maxDepth == 8 * max_population + 32 &&
                ordinary_context.m_maxGraphBytes == max_save_bytes &&
                ordinary_context.m_allowGraphClass(CGame::staticClassInfo()) &&
                !ordinary_context.m_allowGraphClass(CArchiveAliasProbe::staticClassInfo()),
            "document identity, limits or class authorization changed");
    require(formats().front() == &format<CText>(), "revised text must be ALife's primary format");
    require(format<CText>().m_pInlineGraph && format<CText>().m_pTreeClassRead &&
                format<CText>().m_pSequenceHasItem &&
                std::count(formats().begin(), formats().end(), &format<CText>()) == 1 &&
                formats().back() == &format<CLegacyText>(),
            "ALife must select revised Text once and retain explicit legacy migration");
    {
        CBookmark bookmark;
        editor::CSession session;
        session.select(bookmark);
        session.addGenericText("Future bookmark field", "42");
        require(bookmark.genericData()->m_format == format<CText>().m_id,
                "editor created opaque data in a different format from normal saves");
        require(session.undo() && !bookmark.genericData(), "generic field undo failed");
    }
    {
        CBookmark bookmark;
        bookmark.m_position = {7, 12};
        for (auto f : formats()) {
            std::istringstream in(encode(bookmark, *f, true));
            auto copy = decode<CBookmark>(in, *f, true);
            require(copy->m_position.m_x == 7 && copy->m_position.m_y == 12,
                    "custom bookmark codec round trip");
            bookmark.m_position = {64, 0};
            bool rejected = false;
            try {
                (void)encode(bookmark, *f, true);
            } catch (const CError&) {
                rejected = true;
            }
            require(rejected, "invalid bookmark coordinate written");
            bookmark.m_position = {7, 12};
        }
    }
    {
        // Recovery is an inspection-only path. An unavailable terrain class
        // retains its coordinates and original fields; do not simulate it.
        CLevel level;
        auto food = std::make_shared<CFood>();
        food->m_x = 3;
        food->m_y = 4;
        food->m_nutrition = 17;
        level.m_terrain.push_back(food);
        auto bytes = encode(level, format<CText>(), true);
        const std::string known = "\"Food patch\"";
        const auto offset = bytes.find(known);
        require(offset != std::string::npos, "missing native terrain class header");
        bytes.replace(offset, known.size(), "\"Unavailable terrain\"");
        bool rejected = false;
        try {
            std::istringstream strict(bytes);
            (void)read_tree_strict(strict, format<CText>(), context(), CLevel::staticClassInfo());
        } catch (const CError&) {
            rejected = true;
        }
        require(rejected, "strict level load accepted missing terrain");
        auto recovery = context();
        recovery.m_allowUnknownGraphClass = [](std::string_view name, const CClassInfo& base) {
            return name == "Unavailable terrain" && &base == &CTerrain::staticClassInfo();
        };
        recovery.m_unknownClasses = UnknownClassPolicy::PRESERVE;
        std::istringstream input(bytes);
        auto restored = std::dynamic_pointer_cast<CLevel>(read_tree_permissive<CTerrain>(
            input, format<CText>(), recovery, CLevel::staticClassInfo()));
        require(restored && restored->m_terrain.size() == 1, "missing terrain recovery failed");
        auto unknown = restored->m_terrain.front();
        require(unknown && unknown->m_x == 3 && unknown->m_y == 4 && unknown->genericData() &&
                    unknown->genericData()->m_pUnknownClass &&
                    unknown->genericData()->m_pUnknownClass->name() == "Unavailable terrain" &&
                    unknown->genericProperties().size() == 1 &&
                    unknown->genericProperties().front().m_key == "Nutrition",
                "terrain recovery evidence lost");
        std::ostringstream output;
        write_tree(output, *restored, format<CText>(), recovery);
        require(output.str() == bytes, "recovered terrain changed original bytes");
    }
    {
        auto& catalog = living_types();
        auto temporary = catalog.appendNamed("Temporary", [] {
            auto p = std::make_unique<CLivingType>();
            p->m_metabolism = 3;
            return p;
        });
        {
            CCreature creature;
            creature.set_type(temporary);
            require(!catalog.resident(temporary) && catalog.count(temporary) == 1,
                    "temporary prototype eagerly loaded");
            require(creature.m_livingType->m_metabolism == 3, "temporary prototype value");
            bool refused = false;
            try {
                catalog.erase(temporary);
            } catch (const std::logic_error&) {
                refused = true;
            }
            require(refused, "retained prototype deletion allowed");
            CCreature duplicate = creature;
            require(catalog.count(temporary) == 2, "copy did not retain temporary prototype");
        }
        require(catalog.count(temporary) == 0, "temporary prototype leaked retain");
        catalog.erase(temporary);
        auto replacement =
            catalog.appendNamed("Replacement", [] { return std::make_unique<CLivingType>(); });
        require(replacement > temporary && !catalog.validId(temporary),
                "retired prototype slot reused");
        catalog.erase(replacement);
        const auto extent = catalog.extent();
        auto reinstated = catalog.appendNamed("Temporary", [] {
            auto p = std::make_unique<CLivingType>();
            p->m_metabolism = 7;
            return p;
        });
        require(reinstated == temporary && catalog.extent() == extent &&
                    !catalog.resident(reinstated) && catalog.count(reinstated) == 0,
                "same-name prototype did not reinstate its original slot");
        {
            CCreature creature;
            creature.set_type(reinstated);
            require(creature.m_livingType->m_metabolism == 7, "reinstated prototype loader");
        }
        catalog.erase(reinstated);
    }
    {
        CCreature c;
        require(c.movement_enabled() && c.behavior() == Behavior::NORMAL && c.modifier() == 0 &&
                    c.drive() == 2,
                "semantic status defaults mismatch");
        scripting::CSession script;
        auto token = script.bind(c);
        require(std::get<double>(script.invoke(token, "heal", {})) == 30,
                "parameter default failed");
        auto& heal = c.classInfo().method("heal");
        require(lo6rs::memory::any_cast<int>(heal.parameters()[0].m_pType->defaultValue()) == 5,
                "independent type default failed");
        editor::CSession edit;
        edit.select(c);
        edit.reset("energy");
        require(c.m_energy == 20, "energy reset failed");
        edit.editBitfieldText("status", "behavior", "\"Rest\"");
        require(c.behavior() == Behavior::REST, "packed enum edit failed");
        edit.editBitfieldText("status", "modifier", "-2");
        require(c.modifier() == -2, "signed packed edit failed");
        script.setBitfield(token, "status", "drive", 3.0);
        require(c.drive() == 3, "script packed edit failed");
        edit.reset("status");
        require(c.movement_enabled() && c.behavior() == Behavior::NORMAL && c.modifier() == 0 &&
                    c.drive() == 2,
                "packed reset failed");
    }
    // Reference xorshift32 sequence from seed 1; test raw and bounded values.
    std::uint32_t state = 1;
    for (std::uint32_t expected : {270369u, 67634689u, 2647435461u, 307599695u, 2398689233u}) {
        require(random(state, 100) == static_cast<int>(expected % 100) && state == expected,
                "PRNG reference sequence changed");
    }
    for (auto invalid : {0u, 1u}) {
        auto value = invalid;
        bool rejected = false;
        try {
            (void)random(value, invalid ? 0 : 1);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected && value == invalid, "invalid PRNG arguments changed state");
    }
    test_prototype_retention();
    test_native_object_copy();
    test_mechanics();
    test_prototypes();
    test_packed_status();
    test_target_graph();
}
} // namespace alife
