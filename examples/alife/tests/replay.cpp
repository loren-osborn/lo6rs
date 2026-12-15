/** @file
 * @brief Catalog-backed integrated document and deterministic replay acceptance.
 */
#include "tests/contract_support.hpp"

namespace alife {
void check_target_aliases(const CGame& original, const CGame& restored) {
    std::size_t creature_edges = 0, food_edges = 0;
    std::unordered_set<const CObject*> targets;
    bool shared_bool = false;
    for (std::size_t i = 0; i < original.m_creatures.size(); ++i) {
        auto& a = original.m_creatures[i];
        auto& b = restored.m_creatures[i];
        if (auto target_ptr = a->m_pCreatureTarget.lock()) {
            auto pos =
                std::find(original.m_creatures.begin(), original.m_creatures.end(), target_ptr);
            require(pos != original.m_creatures.end() &&
                        b->m_pCreatureTarget.lock() ==
                            restored.m_creatures[static_cast<std::size_t>(
                                pos - original.m_creatures.begin())],
                    "restored creature intention points to wrong object");
            ++creature_edges;
            shared_bool |= !targets.insert(target_ptr.get()).second;
        } else
            require(b->m_pCreatureTarget.expired(), "null creature intention changed");
        if (auto target_ptr = a->m_pFoodTarget.lock()) {
            auto pos = std::find(original.m_pLevel->m_terrain.begin(),
                                 original.m_pLevel->m_terrain.end(), target_ptr);
            require(pos != original.m_pLevel->m_terrain.end() &&
                        b->m_pFoodTarget.lock() ==
                            restored.m_pLevel->m_terrain[static_cast<std::size_t>(
                                pos - original.m_pLevel->m_terrain.begin())],
                    "restored food intention points to wrong object");
            ++food_edges;
            shared_bool |= !targets.insert(target_ptr.get()).second;
        } else
            require(b->m_pFoodTarget.expired(), "null food intention changed");
    }
    require(creature_edges && food_edges && shared_bool,
            "sample does not exercise meaningful target sharing");
}
void self_test(const fs::path& directory, const std::optional<fs::path>& checkpoints) {
    test_local_contracts();
    discover(directory);
    {
        const auto index = levels().findCanonicalId(FILENAMES[0]);
        LevelRef ref(index);
        metadata::CSnapshot snapshot;
        editor::CSession inspector;
        snapshot.attach(inspector);
        require(inspector.readOnly() && &inspector.inspect() == &snapshot.root(),
                "metadata is not read-only");
        require(!levels().resident(index) && levels().count(index) == 1,
                "metadata inspection loaded or retained a level");
    }
    for (const auto* name_ptr : FILENAMES) {
        auto index = levels().findCanonicalId(name_ptr);
        require(!levels().resident(index), "level should start unloaded");
        {
            LevelRef reference(index);
            require(!levels().resident(index) && levels().count(index) == 1,
                    "retaining loaded the level");
            // Associative properties retain named level resources without
            // forcing loading, regardless of the map's native iteration order.
            if (std::string_view(name_ptr) == FILENAMES[0]) {
                using NamedLevels = std::unordered_map<std::string, LevelRef>;
                auto named_type_ptr = unordered_map_type<std::string, LevelRef>(
                    string_type(), resource_index_type<LevelRef>());
                NamedLevels named;
                named.emplace("starting level", reference);
                require(levels().count(index) == 2 && !levels().resident(index),
                        "associative retention loaded a level");
                std::size_t visited = 0;
                named_type_ptr->visitResourceReferences(&named, [&](const CListBase& list, int id) {
                    require(&list == &levels() && id == index, "wrong associative resource edge");
                    ++visited;
                });
                require(visited == 1, "missing associative resource edge");
                for (auto f_ptr : formats()) {
                    std::stringstream bytes;
                    named_type_ptr->write(bytes, &named, *f_ptr, context());
                    NamedLevels restored;
                    named_type_ptr->read(bytes, &restored, *f_ptr, context());
                    require(restored.at("starting level").index() == index &&
                                levels().count(index) == 3 && !levels().resident(index),
                            "associative named resource roundtrip");
                }
            }
            require(levels().count(index) == 1 && !levels().resident(index),
                    "associative resource retention leaked");
            const auto& original = *reference->m_pData;
            auto initial = encode(original, format<CText>(), true);
            require(levels().resident(index), "dereference did not load");
            if (std::string_view(name_ptr) == FILENAMES[0]) {
                // Mixed-format acceptance: independent reflected level and
                // bookmark roots in a bounded text section followed by data.
                CBookmark bookmark;
                bookmark.m_position = {7, 12};
                const CObject* roots[] = {&original, &bookmark};
                auto section = encode_tree_section(roots, format<CText>(), context());
                const std::string tail("\0\xff", 2);
                std::istringstream stream(section + tail, std::ios::binary);
                auto restored =
                    read_tree_section_strict(stream, section.size(), format<CText>(), context());
                require(restored.size() == 2, "bounded ALife metadata root count");
                auto level_ptr = std::dynamic_pointer_cast<CLevel>(restored[0]);
                auto saved_bookmark_ptr = std::dynamic_pointer_cast<CBookmark>(restored[1]);
                require(level_ptr && saved_bookmark_ptr, "bounded ALife metadata root classes");
                validate(*level_ptr);
                require(encode(*level_ptr, format<CText>(), true) == initial &&
                            saved_bookmark_ptr->m_position.m_x == 7 &&
                            saved_bookmark_ptr->m_position.m_y == 12 &&
                            std::string(std::istreambuf_iterator<char>(stream), {}) == tail,
                        "bounded ALife metadata or following payload changed");
                // A missing terrain definition is a recovery-only asset,
                // not a valid simulation level. Preserve its native position
                // and opaque properties, then reread with the actual class.
                auto missing = initial;
                const auto wall_header = missing.find("\"Wall\" {");
                require(wall_header != std::string::npos, "missing terrain fixture");
                missing.replace(wall_header, 6, "\"Future wall\"");
                bool rejected_missing_bool = false;
                try {
                    std::istringstream strict(missing);
                    (void)read_tree(strict, format<CText>(), context());
                } catch (const CLegacyException&) {
                    rejected_missing_bool = true;
                }
                require(rejected_missing_bool,
                        "normal level load accepted an unknown terrain class");
                auto recovery = context();
                recovery.policy().m_allowUnknownGraphClass = [](std::string_view name,
                                                                const CClassInfo& base) {
                    return name == "Future wall" && &base == &CTerrain::GetStaticClassInfo();
                };
                recovery.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
                recovery.policy().m_unknownPropertyCandidates =
                    [](const CUnknownPropertySet&, const CUnknownProperty& property,
                       const CFormat&) -> memory::Vector<TypePtr> {
                    if (property.m_name == "Current HP")
                        return {integer_type<int>(1, 100)};
                    return {};
                };
                recovery.policy().m_bPromoteUnknownProperties = true;
                std::istringstream missing_input(missing);
                auto recovered_level_ptr = std::dynamic_pointer_cast<CLevel>(
                    read_tree(missing_input, format<CText>(), recovery));
                require(recovered_level_ptr &&
                            recovered_level_ptr->m_terrain.size() == original.m_terrain.size(),
                        "recovered level lost terrain");
                auto placeholder_ptr =
                    std::dynamic_pointer_cast<CTerrain>(recovered_level_ptr->m_terrain.front());
                require(placeholder_ptr &&
                            placeholder_ptr->m_x == original.m_terrain.front()->m_x &&
                            placeholder_ptr->m_y == original.m_terrain.front()->m_y &&
                            placeholder_ptr->genericProperties().size() == 2,
                        "unknown terrain lost position or opaque properties");
                auto* evidence_ptr = placeholder_ptr->genericData();
                require(evidence_ptr && evidence_ptr->m_pUnknownClass &&
                            evidence_ptr->m_pUnknownDefinitions &&
                            evidence_ptr->m_pUnknownClass->name() == "Future wall" &&
                            evidence_ptr->m_pUnknownDefinitions->m_instanceCount == 1 &&
                            evidence_ptr->m_pUnknownClass->m_missingRequiredMetadata.empty(),
                        "unknown terrain population or metadata diagnostics missing");
                auto hp_ptr = evidence_ptr->m_pUnknownDefinitions->find("Current HP");
                require(hp_ptr && hp_ptr->m_observedInstances == 1 && hp_ptr->m_pSuggestedType,
                        "unknown terrain HP candidate missing");
                auto field = std::find_if(evidence_ptr->m_properties.begin(),
                                          evidence_ptr->m_properties.end(),
                                          [](const auto& p) { return p.m_key == "Current HP"; });
                require(field != evidence_ptr->m_properties.end() && field->m_pPromoted &&
                            field->m_pPromoted->get<int>() ==
                                dynamic_cast<const CWall&>(*original.m_terrain.front()).m_hp,
                        "unknown terrain HP promotion failed");
                editor::CSession recovered_editor;
                recovered_editor.select(*placeholder_ptr);
                const auto before_hp = field->m_pPromoted->get<int>();
                auto reflected_hp = reflected_property(CObjectView(*placeholder_ptr), "Current HP");
                require(reflected_hp.inferred() &&
                            lo6rs::memory::any_cast<int>(reflected_hp.boxed()) == before_hp,
                        "ordinary inferred terrain reflection failed");
                editor::CCommandModel recovery_commands(recovered_editor);
                const auto edit_result = recovery_commands.execute("set \"Current HP\" 7");
                require(edit_result.m_message.empty() &&
                            lo6rs::memory::any_cast<int>(reflected_hp.boxed()) == 7,
                        "ordinary inferred terrain command edit failed");
                require(recovered_editor.undo() &&
                            lo6rs::memory::any_cast<int>(reflected_hp.boxed()) == before_hp,
                        "ordinary inferred terrain undo failed");
                std::ostringstream recovered_text;
                write_tree(recovered_text, *recovered_level_ptr, format<CText>(), recovery);
                require(recovered_text.str() == missing, "unknown terrain re-export changed bytes");
                auto repaired = recovered_text.str();
                repaired.replace(wall_header, std::string_view("\"Future wall\"").size(),
                                 "\"Wall\"");
                std::istringstream repaired_input(repaired);
                auto restored_level_ptr = std::dynamic_pointer_cast<CLevel>(
                    read_tree(repaired_input, format<CText>(), context()));
                require(restored_level_ptr &&
                            encode(*restored_level_ptr, format<CText>(), true) == initial,
                        "authoritative terrain reconstruction failed");
                validate(*restored_level_ptr);
                // Move the actual level dimensions out of its reflected body
                // and into the construction header of an independent format.
                CLevel asset_source = original;
                // Non-default dimensions make the constructor contract
                // observable even when the input sample has default values.
                asset_source.m_width = original.m_width + 1;
                asset_source.m_height = original.m_height + 1;
                validate(asset_source);
                auto asset_initial = encode(asset_source, format<CText>(), true);
                const CObject* asset_roots[] = {&asset_source, &bookmark};
                auto asset_context = context();
                asset_context.select(CLevelSettings::GetStaticClassInfo(), "asset-header");
                const auto& asset_format = format<CAssetHeaderBinary>();
                auto asset = encode_tree_section(asset_roots, asset_format, asset_context);
                std::istringstream asset_stream(asset + tail, std::ios::binary);
                auto decoded_asset = read_tree_section_strict(asset_stream, asset.size(),
                                                              asset_format, asset_context);
                require(decoded_asset.size() == 2, "asset header root count");
                auto asset_level_ptr = std::dynamic_pointer_cast<CLevel>(decoded_asset[0]);
                auto asset_bookmark_ptr = std::dynamic_pointer_cast<CBookmark>(decoded_asset[1]);
                require(asset_level_ptr && asset_bookmark_ptr, "asset header root classes");
                validate(*asset_level_ptr);
                require(encode(*asset_level_ptr, format<CText>(), true) == asset_initial &&
                            asset_bookmark_ptr->m_position.m_x == 7 &&
                            asset_bookmark_ptr->m_position.m_y == 12 &&
                            std::string(std::istreambuf_iterator<char>(asset_stream), {}) == tail,
                        "asset header dimensions, reflected body or tail changed");
                const CObject* decoded_roots[] = {asset_level_ptr.get(), asset_bookmark_ptr.get()};
                require(encode_tree_section(decoded_roots, asset_format, asset_context) == asset,
                        "asset header round trip changed bytes");
                // The one-byte dimensions follow the ordinary Binary class name.
                auto invalid_asset = asset;
                std::istringstream class_header(asset);
                (void)CCodec<std::string, CBinary>::read(class_header, asset_context);
                const auto width_offset = static_cast<std::size_t>(class_header.tellg());
                require(width_offset < asset.size() &&
                            static_cast<unsigned char>(asset[width_offset]) == asset_source.m_width,
                        "asset width not in construction header");
                invalid_asset[width_offset] = 0;
                bool rejected_bool = false;
                try {
                    std::istringstream invalid(invalid_asset);
                    (void)read_tree_section_strict(invalid, invalid_asset.size(), asset_format,
                                                   asset_context);
                } catch (const CLegacyException&) {
                    rejected_bool = true;
                }
                require(rejected_bool, "invalid asset dimensions accepted");
                // Independently locate the raw preview from the two dimensions.
                const auto preview_offset = width_offset + 2;
                const auto preview_size =
                    static_cast<std::size_t>(asset_source.m_width) * asset_source.m_height;
                require(asset.size() >= preview_offset + preview_size,
                        "missing asset body preview");
                std::string expected_preview(preview_size, '\0');
                for (const auto& terrain : asset_source.m_terrain)
                    expected_preview[static_cast<std::size_t>(terrain->m_y) * asset_source.m_width +
                                     terrain->m_x] = '\1';
                require(asset.substr(preview_offset, preview_size) == expected_preview,
                        "specialized asset preview bytes differ");
                invalid_asset = asset;
                invalid_asset[preview_offset] ^= 1;
                rejected_bool = false;
                try {
                    std::istringstream invalid(invalid_asset);
                    (void)read_tree_section_strict(invalid, invalid_asset.size(), asset_format,
                                                   asset_context);
                } catch (const CLegacyException&) {
                    rejected_bool = true;
                }
                require(rejected_bool, "inconsistent asset preview accepted");
                // A separate reflected image document exercises the semantic
                // image property without changing ordinary level/save schemas.
                CTerrainPreview preview;
                preview.m_image.m_width = asset_source.m_width;
                preview.m_image.m_height = asset_source.m_height;
                preview.m_image.m_format = PixelFormat::INDEXED8;
                preview.m_image.m_palette.m_bytes = {0, 0, 0, 255, 255, 255, 255, 255};
                preview.m_image.m_pixels.m_bytes.assign(expected_preview.begin(),
                                                        expected_preview.end());
                preview.m_boundary = CPolygon<int>({{0, 0},
                                                    {asset_source.m_width, 0},
                                                    {asset_source.m_width, asset_source.m_height},
                                                    {0, asset_source.m_height}});
                preview.m_color = {50, 80, 120, 255};
                preview.m_label = CString("Terrain occupancy");
                for (auto f_ptr : formats()) {
                    std::stringstream bytes;
                    std::shared_ptr<CTerrainPreview> copy_ptr;
                    if (f_ptr->m_pTreeClassRead || f_ptr->m_pTreeClassContextRead) {
                        write_tree(bytes, preview, *f_ptr, context());
                        copy_ptr = std::dynamic_pointer_cast<CTerrainPreview>(
                            read_tree(bytes, *f_ptr, context()));
                    } else {
                        write_object(bytes, preview, *f_ptr, context());
                        copy_ptr = std::make_shared<CTerrainPreview>();
                        read_object(bytes, *copy_ptr, *f_ptr, context());
                    }
                    require(copy_ptr && copy_ptr->m_image == preview.m_image &&
                                copy_ptr->m_boundary == preview.m_boundary &&
                                copy_ptr->m_color == preview.m_color &&
                                copy_ptr->m_label == preview.m_label,
                            "terrain preview round trip changed values");
                    editor::CSession image_editor;
                    image_editor.select(*copy_ptr);
                    image_editor.edit("image", CImage{});
                    require(copy_ptr->m_image.m_width == 0 && image_editor.undo() &&
                                copy_ptr->m_image == preview.m_image,
                            "terrain image replacement/undo failed");
                    image_editor.editPath("boundary", {1, 0}, asset_source.m_width - 1);
                    require(copy_ptr->m_boundary.m_vertices.at(1).m_x == asset_source.m_width - 1 &&
                                image_editor.undo() && copy_ptr->m_boundary == preview.m_boundary,
                            "terrain polygon coordinate edit/undo failed");
                }
            }
            // Round-trip each baseline through every configured illustrative codec.
            for (auto f_ptr : {&format<CLegacyText>(), &format<CBinary>(), &format<CWire>()}) {
                auto legacy_bytes = encode(baseline_from(original), *f_ptr, true, false, true);
                std::istringstream legacy_stream(legacy_bytes, std::ios::binary);
                auto migrated_ptr = decode<CBaseline>(legacy_stream, *f_ptr, true, true);
                require(encode(*materialize(*migrated_ptr), format<CText>(), true) == initial,
                        "legacy profile changed level data");
            }
            for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
                auto bytes = encode(original, *f_ptr, true);
                std::istringstream in(bytes, std::ios::binary);
                auto copy_ptr = decode<CLevel>(in, *f_ptr, true);
                validate(*copy_ptr);
                require(encode(*copy_ptr, format<CText>(), true) == initial &&
                            copy_ptr->m_terrain.front() != original.m_terrain.front() &&
                            encode(*copy_ptr, *f_ptr, true) == bytes,
                        "level round trip differs or aliases original");
                editor::CSession editor;
                editor.select(*copy_ptr);
                auto previous = copy_ptr->m_mutationRate;
                editor.edit("mutation_rate", previous + 1);
                require(copy_ptr->m_mutationRate == previous + 1, "reflection edit failed");
                editor.undo();
                require(encode(*copy_ptr, format<CText>(), true) == initial, "undo failed");
                editor.redo();
                require(copy_ptr->m_mutationRate == previous + 1, "redo failed");
            }
            auto game_ptr = new_game(name_ptr);
            if (std::string_view(name_ptr) == FILENAMES[0]) {
                // Baseline is an inline Level, the running Level is owned.
                // Recovery must aggregate both instances of the same class.
                auto future = encode(*game_ptr, format<CText>(), false, true);
                const auto title = std::string_view("\"Title\" = ");
                auto first = future.find(title);
                auto second = future.find(title, first + title.size());
                require(first != std::string::npos && second != std::string::npos,
                        "embedded level population fixture");
                auto add_rating = [&](std::size_t at, std::string_view value) {
                    auto end = future.find(';', at);
                    require(end != std::string::npos, "missing level title terminator");
                    future.insert(end + 1, " \"Future rating\" = " + std::string(value) + ";");
                };
                add_rating(second, "2.5");
                add_rating(first, "12");
                auto recovery = context(true);
                recovery.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
                recovery.policy().m_bPromoteUnknownProperties = true;
                recovery.policy().m_unknownPropertyCandidates =
                    [](const CUnknownPropertySet&, const CUnknownProperty& property,
                       const CFormat&) -> memory::Vector<TypePtr> {
                    if (property.m_name == "Future rating")
                        return {integer_type<int>(), float_type<double>()};
                    return {};
                };
                std::istringstream future_input(future);
                auto graph = read_graph(future_input, format<CText>(), recovery);
                auto& restored_game = dynamic_cast<CGame&>(graph.at(0));
                auto* baseline_ptr = restored_game.m_baseline.genericData();
                auto* running_ptr = restored_game.m_pLevel->genericData();
                require(baseline_ptr && running_ptr && baseline_ptr->m_pUnknownDefinitions &&
                            baseline_ptr->m_pUnknownDefinitions ==
                                running_ptr->m_pUnknownDefinitions &&
                            baseline_ptr->m_pUnknownDefinitions->m_instanceCount == 2,
                        "embedded and owning levels did not share a recovery population");
                auto* rating_ptr = baseline_ptr->m_pUnknownDefinitions->find("Future rating");
                require(rating_ptr && rating_ptr->m_observedInstances == 2 &&
                            rating_ptr->m_pSuggestedType &&
                            rating_ptr->m_pSuggestedType->nativeType() == ilcpl::type_id<double>(),
                        "whole-level population rating inference failed");
                require(baseline_ptr->m_properties.front().m_pPromoted->get<double>() == 12 &&
                            running_ptr->m_properties.front().m_pPromoted->get<double>() == 2.5,
                        "level rating promotion failed");
                // Recovery-only fixture; never simulate or replace the live game.
            }
            require(levels().count(index) == 1 && levels().purge() == 0,
                    "baseline lease was purged");
            // A weak reference to a live object must resolve to the exact
            // shared object from the population, not a duplicate allocation.
            auto before = encode(*game_ptr, format<CText>(), false);
            std::istringstream initial_stream(before);
            auto initial_copy_ptr = decode<CGame>(initial_stream, format<CText>(), false);
            validate(*initial_copy_ptr);
            require(initial_copy_ptr->m_pTracked.lock() == initial_copy_ptr->m_creatures.front(),
                    "weak identity lost");
            require(initial_copy_ptr->m_pLandmark == initial_copy_ptr->m_pLevel->m_terrain.front(),
                    "DAG identity lost");
            require(encode(initial_copy_ptr->m_baseline, format<CText>(), true) == initial,
                    "original tree not embedded");
            auto wall_ptr = std::dynamic_pointer_cast<CWall>(initial_copy_ptr->m_pLandmark);
            editor::CSession alias_editor;
            alias_editor.select(*wall_ptr);
            alias_editor.edit("hp", 99);
            require(static_cast<CWall&>(*initial_copy_ptr->m_pLevel->m_terrain.front()).m_hp == 99,
                    "DAG edit did not propagate");
            alias_editor.undo();
            initial_copy_ptr.reset();
            advance(*game_ptr, 400);
            auto check_ecology = [&] {
                require(std::any_of(game_ptr->m_creatures.begin(), game_ptr->m_creatures.end(),
                                    [](const auto& c) { return hunter(*c); }) &&
                            std::any_of(game_ptr->m_creatures.begin(), game_ptr->m_creatures.end(),
                                        [](const auto& c) { return !hunter(*c); }) &&
                            game_ptr->m_nextId >
                                original.m_grazerStart + original.m_hunterStart + 1,
                        "sample ecology did not sustain both species and reproduce");
            };
            check_ecology();
            // Reconstruct each codec directly from the live checkpoint, rather than
            // decoding an intermediate Binary copy three times. The CLI tests
            // consume these exact checked bytes in fresh processes.
            std::vector<std::shared_ptr<CGame>> standalone_replays;
            for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
                auto bytes = encode(*game_ptr, *f_ptr, false);
                std::istringstream in(bytes, std::ios::binary);
                auto resumed_ptr = decode<CGame>(in, *f_ptr, false);
                validate(*resumed_ptr);
                require(encode(*resumed_ptr, *f_ptr, false, true) ==
                            encode(*game_ptr, *f_ptr, false, true),
                        "save round trip differs");
                require(resumed_ptr->m_pLandmark == resumed_ptr->m_pLevel->m_terrain.front(),
                        "DAG identity lost");
                check_target_aliases(*game_ptr, *resumed_ptr);
                if (checkpoints) {
                    const char* extension_ptr = f_ptr == &format<CText>()     ? ".save"
                                                : f_ptr == &format<CBinary>() ? ".bin"
                                                                              : ".wire";
                    write_new(*checkpoints / "saves" /
                                  (fs::path(name_ptr).stem().string() + "-400" + extension_ptr),
                              bytes);
                } else {
                    standalone_replays.push_back(std::move(resumed_ptr));
                }
            }
            advance(*game_ptr, 100);
            if (checkpoints)
                save(*checkpoints / (fs::path(name_ptr).stem().string() + "-direct.bin"), *game_ptr,
                     false);
            check_ecology();
            if (!checkpoints) {
                const auto expected = encode(*game_ptr, format<CBinary>(), false, true);
                for (auto& resumed : standalone_replays) {
                    advance(*resumed, 100);
                    require(encode(*resumed, format<CBinary>(), false, true) == expected,
                            "resumed simulation diverged");
                }
            }
            require(encode(original, format<CText>(), true) == initial, "simulation changed level");
            display(*game_ptr->m_pLevel, game_ptr.get());
        }
        require(levels().count(index) == 0 && levels().purge() == 1 && !levels().resident(index),
                "unused level was not purged");
    }
    std::cout << "ALife reflection, retention and deterministic replay PASS\n";
}
} // namespace alife
