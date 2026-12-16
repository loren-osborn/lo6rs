/** @file
 * @brief Allocation, recovery, custom codecs and local semantic contracts.
 */
#include "tests/contract_support.hpp"
#include "allocation_profile.hpp"

namespace alife {
void test_allocation_profile() {
    const auto before = allocation_profile::snapshot();
    auto* ptr = memory::allocate(128, 64);
    auto* zero_ptr = memory::allocate(0, alignof(int));
    const auto during = allocation_profile::snapshot();
    memory::deallocate(zero_ptr, 0, alignof(int));
    memory::deallocate(ptr, 128, 64);
    const auto after = allocation_profile::snapshot();
    require(during.m_allocations == before.m_allocations + 2 &&
                during.m_liveBytes == before.m_liveBytes + 128,
            "provider allocation accounting mismatch");
    require(after.m_deallocations == before.m_deallocations + 2 &&
                after.m_liveBytes == before.m_liveBytes &&
                after.m_allocatedBytes == before.m_allocatedBytes + 128 &&
                after.m_freedBytes == before.m_freedBytes + 128 &&
                after.m_peakBytes >= during.m_liveBytes,
            "provider deallocation accounting mismatch");
    {
        auto object_ptr = memory::make_shared<int>(42);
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
    require(
        ordinary_context.identityEncoding() == ObjectIdentityEncoding::ADDRESS32 &&
            canonical_context.identityEncoding() == ObjectIdentityEncoding::SEQUENTIAL &&
            ordinary_context.limits().m_maxCollection == 8192 &&
            ordinary_context.limits().m_maxDepth == 8 * MAX_POPULATION + 32 &&
            ordinary_context.limits().m_maxGraphBytes == MAX_SAVE_BYTES &&
            ordinary_context.policy().m_allowGraphClass(CGame::GetStaticClassInfo()) &&
            !ordinary_context.policy().m_allowGraphClass(CArchiveAliasProbe::GetStaticClassInfo()),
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
        for (auto f_ptr : formats()) {
            std::istringstream in(encode(bookmark, *f_ptr, true));
            auto copy_ptr = decode<CBookmark>(in, *f_ptr, true);
            require(copy_ptr->m_position.m_x == 7 && copy_ptr->m_position.m_y == 12,
                    "custom bookmark codec round trip");
            bookmark.m_position = {64, 0};
            bool rejected_bool = false;
            try {
                (void)encode(bookmark, *f_ptr, true);
            } catch (const CLegacyException&) {
                rejected_bool = true;
            }
            require(rejected_bool, "invalid bookmark coordinate written");
            bookmark.m_position = {7, 12};
        }
    }
    {
        // Recovery is an inspection-only path. An unavailable terrain class
        // retains its coordinates and original fields; do not simulate it.
        CLevel level;
        auto food_ptr = std::make_shared<CFood>();
        food_ptr->m_x = 3;
        food_ptr->m_y = 4;
        food_ptr->m_nutrition = 17;
        level.m_terrain.push_back(food_ptr);
        auto bytes = encode(level, format<CText>(), true);
        const std::string known = "\"Food patch\"";
        const auto offset = bytes.find(known);
        require(offset != std::string::npos, "missing native terrain class header");
        bytes.replace(offset, known.size(), "\"Unavailable terrain\"");
        bool rejected_bool = false;
        try {
            std::istringstream strict(bytes);
            (void)read_tree_strict(strict, format<CText>(), context(),
                                   CLevel::GetStaticClassInfo());
        } catch (const CLegacyException&) {
            rejected_bool = true;
        }
        require(rejected_bool, "strict level load accepted missing terrain");
        auto recovery = context();
        recovery.policy().m_allowUnknownGraphClass = [](std::string_view name,
                                                        const CClassInfo& base) {
            return name == "Unavailable terrain" && &base == &CTerrain::GetStaticClassInfo();
        };
        recovery.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
        std::istringstream input(bytes);
        auto restored_ptr = std::dynamic_pointer_cast<CLevel>(read_tree_permissive<CTerrain>(
            input, format<CText>(), recovery, CLevel::GetStaticClassInfo()));
        require(restored_ptr && restored_ptr->m_terrain.size() == 1,
                "missing terrain recovery failed");
        auto unknown_ptr = restored_ptr->m_terrain.front();
        require(unknown_ptr && unknown_ptr->m_x == 3 && unknown_ptr->m_y == 4 &&
                    unknown_ptr->genericData() && unknown_ptr->genericData()->m_pUnknownClass &&
                    unknown_ptr->genericData()->m_pUnknownClass->name() == "Unavailable terrain" &&
                    unknown_ptr->genericProperties().size() == 1 &&
                    unknown_ptr->genericProperties().front().m_key == "Nutrition",
                "terrain recovery evidence lost");
        std::ostringstream output;
        write_tree(output, *restored_ptr, format<CText>(), recovery);
        require(output.str() == bytes, "recovered terrain changed original bytes");
    }
    {
        auto& catalog = living_types();
        auto temporary = catalog.appendNamed("Temporary", [] {
            auto ptr = std::make_unique<CLivingType>();
            ptr->m_metabolism = 3;
            return ptr;
        });
        {
            CCreature creature;
            creature.setType(temporary);
            require(!catalog.resident(temporary) && catalog.count(temporary) == 1,
                    "temporary prototype eagerly loaded");
            require(creature.m_livingType->m_metabolism == 3, "temporary prototype value");
            bool refused_bool = false;
            try {
                catalog.erase(temporary);
            } catch (const std::logic_error&) {
                refused_bool = true;
            }
            require(refused_bool, "retained prototype deletion allowed");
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
            auto ptr = std::make_unique<CLivingType>();
            ptr->m_metabolism = 7;
            return ptr;
        });
        require(reinstated == temporary && catalog.extent() == extent &&
                    !catalog.resident(reinstated) && catalog.count(reinstated) == 0,
                "same-name prototype did not reinstate its original slot");
        {
            CCreature creature;
            creature.setType(reinstated);
            require(creature.m_livingType->m_metabolism == 7, "reinstated prototype loader");
        }
        catalog.erase(reinstated);
    }
    {
        CCreature c;
        require(c.movementEnabled() && c.behavior() == Behavior::NORMAL && c.modifier() == 0 &&
                    c.drive() == 2,
                "semantic status defaults mismatch");
        scripting::CSession script;
        auto token = script.bind(c);
        require(std::get<double>(script.invoke(token, "heal", {})) == 30,
                "parameter default failed");
        auto& heal = c.GetClassInfo().method("heal");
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
        require(c.movementEnabled() && c.behavior() == Behavior::NORMAL && c.modifier() == 0 &&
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
        bool rejected_bool = false;
        try {
            (void)random(value, invalid ? 0 : 1);
        } catch (const std::exception&) {
            rejected_bool = true;
        }
        require(rejected_bool && value == invalid, "invalid PRNG arguments changed state");
    }
    test_prototype_retention();
    test_native_object_copy();
    test_mechanics();
    test_prototypes();
    test_packed_status();
    test_target_graph();
}
} // namespace alife
