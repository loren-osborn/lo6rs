/** @file
 * @brief Catalog-backed integrated document and deterministic replay acceptance.
 */
#include "tests/contract_support.hpp"

namespace alife {
void check_target_aliases(const CGame& original, const CGame& restored) {
    std::size_t creature_edges = 0, food_edges = 0;
    std::unordered_set<const CObject*> targets;
    bool shared = false;
    for (std::size_t i = 0; i < original.m_creatures.size(); ++i) {
        auto& a = original.m_creatures[i];
        auto& b = restored.m_creatures[i];
        if (auto target = a->m_pCreatureTarget.lock()) {
            auto pos = std::find(original.m_creatures.begin(), original.m_creatures.end(), target);
            require(pos != original.m_creatures.end() &&
                        b->m_pCreatureTarget.lock() == restored.m_creatures[static_cast<std::size_t>(
                                                         pos - original.m_creatures.begin())],
                    "restored creature intention points to wrong object");
            ++creature_edges;
            shared |= !targets.insert(target.get()).second;
        } else
            require(b->m_pCreatureTarget.expired(), "null creature intention changed");
        if (auto target = a->m_pFoodTarget.lock()) {
            auto pos =
                std::find(original.m_pLevel->m_terrain.begin(), original.m_pLevel->m_terrain.end(), target);
            require(pos != original.m_pLevel->m_terrain.end() &&
                        b->m_pFoodTarget.lock() == restored.m_pLevel->m_terrain[static_cast<std::size_t>(
                                                     pos - original.m_pLevel->m_terrain.begin())],
                    "restored food intention points to wrong object");
            ++food_edges;
            shared |= !targets.insert(target.get()).second;
        } else
            require(b->m_pFoodTarget.expired(), "null food intention changed");
    }
    require(creature_edges && food_edges && shared,
            "sample does not exercise meaningful target sharing");
}
void self_test(const fs::path& directory, const std::optional<fs::path>& checkpoints) {
    test_local_contracts();
    discover(directory);
    {
        const auto index = levels().findCanonicalId(filenames[0]);
        LevelRef ref(index);
        metadata::CSnapshot snapshot;
        editor::CSession inspector;
        snapshot.attach(inspector);
        require(inspector.readOnly() && &inspector.inspect() == &snapshot.root(),
                "metadata is not read-only");
        require(!levels().resident(index) && levels().count(index) == 1,
                "metadata inspection loaded or retained a level");
    }
    for (const auto* name : filenames) {
        auto index = levels().findCanonicalId(name);
        require(!levels().resident(index), "level should start unloaded");
        {
            LevelRef reference(index);
            require(!levels().resident(index) && levels().count(index) == 1,
                    "retaining loaded the level");
            // Associative properties retain named level resources without
            // forcing loading, regardless of the map's native iteration order.
            if (std::string_view(name) == filenames[0]) {
                using NamedLevels = std::unordered_map<std::string, LevelRef>;
                auto named_type = unordered_map_type<std::string, LevelRef>(
                    string_type(), resource_index_type<LevelRef>());
                NamedLevels named;
                named.emplace("starting level", reference);
                require(levels().count(index) == 2 && !levels().resident(index),
                        "associative retention loaded a level");
                std::size_t visited = 0;
                named_type->visitResourceReferences(&named, [&](const CListBase& list, int id) {
                    require(&list == &levels() && id == index, "wrong associative resource edge");
                    ++visited;
                });
                require(visited == 1, "missing associative resource edge");
                for (auto f : formats()) {
                    std::stringstream bytes;
                    named_type->write(bytes, &named, *f, context());
                    NamedLevels restored;
                    named_type->read(bytes, &restored, *f, context());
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
            if (std::string_view(name) == filenames[0]) {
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
                auto level = std::dynamic_pointer_cast<CLevel>(restored[0]);
                auto saved_bookmark = std::dynamic_pointer_cast<CBookmark>(restored[1]);
                require(level && saved_bookmark, "bounded ALife metadata root classes");
                validate(*level);
                require(encode(*level, format<CText>(), true) == initial &&
                            saved_bookmark->m_position.m_x == 7 && saved_bookmark->m_position.m_y == 12 &&
                            std::string(std::istreambuf_iterator<char>(stream), {}) == tail,
                        "bounded ALife metadata or following payload changed");
                // A missing terrain definition is a recovery-only asset,
                // not a valid simulation level. Preserve its native position
                // and opaque properties, then reread with the actual class.
                auto missing = initial;
                const auto wall_header = missing.find("\"Wall\" {");
                require(wall_header != std::string::npos, "missing terrain fixture");
                missing.replace(wall_header, 6, "\"Future wall\"");
                bool rejected_missing = false;
                try {
                    std::istringstream strict(missing);
                    (void)read_tree(strict, format<CText>(), context());
                } catch (const CError&) {
                    rejected_missing = true;
                }
                require(rejected_missing, "normal level load accepted an unknown terrain class");
                auto recovery = context();
                recovery.m_allowUnknownGraphClass = [](std::string_view name,
                                                        const CClassInfo& base) {
                    return name == "Future wall" && &base == &CTerrain::staticClassInfo();
                };
                recovery.m_unknownClasses = UnknownClassPolicy::PRESERVE;
                recovery.m_unknownPropertyCandidates =
                    [](const CUnknownPropertySet&, const CUnknownProperty& property,
                       const CFormat&) -> memory::Vector<TypePtr> {
                    if (property.m_name == "Current HP")
                        return {integer_type<int>(1, 100)};
                    return {};
                };
                recovery.m_bPromoteUnknownProperties = true;
                std::istringstream missing_input(missing);
                auto recovered_level = std::dynamic_pointer_cast<CLevel>(
                    read_tree(missing_input, format<CText>(), recovery));
                require(recovered_level &&
                            recovered_level->m_terrain.size() == original.m_terrain.size(),
                        "recovered level lost terrain");
                auto placeholder =
                    std::dynamic_pointer_cast<CTerrain>(recovered_level->m_terrain.front());
                require(placeholder && placeholder->m_x == original.m_terrain.front()->m_x &&
                            placeholder->m_y == original.m_terrain.front()->m_y &&
                            placeholder->genericProperties().size() == 2,
                        "unknown terrain lost position or opaque properties");
                auto* evidence = placeholder->genericData();
                require(evidence && evidence->m_pUnknownClass && evidence->m_pUnknownDefinitions &&
                            evidence->m_pUnknownClass->name() == "Future wall" &&
                            evidence->m_pUnknownDefinitions->m_instanceCount == 1 &&
                            evidence->m_pUnknownClass->m_missingRequiredMetadata.empty(),
                        "unknown terrain population or metadata diagnostics missing");
                auto hp = evidence->m_pUnknownDefinitions->find("Current HP");
                require(hp && hp->m_observedInstances == 1 && hp->m_pSuggestedType,
                        "unknown terrain HP candidate missing");
                auto field = std::find_if(evidence->m_properties.begin(), evidence->m_properties.end(),
                                          [](const auto& p) { return p.m_key == "Current HP"; });
                require(field != evidence->m_properties.end() && field->m_pPromoted &&
                            field->m_pPromoted->get<int>() ==
                                dynamic_cast<const CWall&>(*original.m_terrain.front()).m_hp,
                        "unknown terrain HP promotion failed");
                editor::CSession recovered_editor;
                recovered_editor.select(*placeholder);
                const auto before_hp = field->m_pPromoted->get<int>();
                auto reflected_hp = reflected_property(CObjectView(*placeholder), "Current HP");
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
                write_tree(recovered_text, *recovered_level, format<CText>(), recovery);
                require(recovered_text.str() == missing, "unknown terrain re-export changed bytes");
                auto repaired = recovered_text.str();
                repaired.replace(wall_header, std::string_view("\"Future wall\"").size(),
                                 "\"Wall\"");
                std::istringstream repaired_input(repaired);
                auto restored_level = std::dynamic_pointer_cast<CLevel>(
                    read_tree(repaired_input, format<CText>(), context()));
                require(restored_level && encode(*restored_level, format<CText>(), true) == initial,
                        "authoritative terrain reconstruction failed");
                validate(*restored_level);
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
                asset_context.select(CLevelSettings::staticClassInfo(), "asset-header");
                const auto& asset_format = format<CAssetHeaderBinary>();
                auto asset = encode_tree_section(asset_roots, asset_format, asset_context);
                std::istringstream asset_stream(asset + tail, std::ios::binary);
                auto decoded_asset = read_tree_section_strict(asset_stream, asset.size(),
                                                              asset_format, asset_context);
                require(decoded_asset.size() == 2, "asset header root count");
                auto asset_level = std::dynamic_pointer_cast<CLevel>(decoded_asset[0]);
                auto asset_bookmark = std::dynamic_pointer_cast<CBookmark>(decoded_asset[1]);
                require(asset_level && asset_bookmark, "asset header root classes");
                validate(*asset_level);
                require(encode(*asset_level, format<CText>(), true) == asset_initial &&
                            asset_bookmark->m_position.m_x == 7 && asset_bookmark->m_position.m_y == 12 &&
                            std::string(std::istreambuf_iterator<char>(asset_stream), {}) == tail,
                        "asset header dimensions, reflected body or tail changed");
                const CObject* decoded_roots[] = {asset_level.get(), asset_bookmark.get()};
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
                bool rejected = false;
                try {
                    std::istringstream invalid(invalid_asset);
                    (void)read_tree_section_strict(invalid, invalid_asset.size(), asset_format,
                                                   asset_context);
                } catch (const CError&) {
                    rejected = true;
                }
                require(rejected, "invalid asset dimensions accepted");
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
                rejected = false;
                try {
                    std::istringstream invalid(invalid_asset);
                    (void)read_tree_section_strict(invalid, invalid_asset.size(), asset_format,
                                                   asset_context);
                } catch (const CError&) {
                    rejected = true;
                }
                require(rejected, "inconsistent asset preview accepted");
                // A separate reflected image document exercises the semantic
                // image property without changing ordinary level/save schemas.
                CTerrainPreview preview;
                preview.m_image.m_width = asset_source.m_width;
                preview.m_image.m_height = asset_source.m_height;
                preview.m_image.m_format = PixelFormat::INDEXED8;
                preview.m_image.m_palette.m_bytes = {0, 0, 0, 255, 255, 255, 255, 255};
                preview.m_image.m_pixels.m_bytes.assign(expected_preview.begin(), expected_preview.end());
                preview.m_boundary = {{0, 0},
                                    {asset_source.m_width, 0},
                                    {asset_source.m_width, asset_source.m_height},
                                    {0, asset_source.m_height}};
                preview.m_color = {50, 80, 120, 255};
                preview.m_label = CString("Terrain occupancy");
                for (auto f : formats()) {
                    std::stringstream bytes;
                    std::shared_ptr<CTerrainPreview> copy;
                    if (f->m_pTreeClassRead || f->m_pTreeClassContextRead) {
                        write_tree(bytes, preview, *f, context());
                        copy = std::dynamic_pointer_cast<CTerrainPreview>(
                            read_tree(bytes, *f, context()));
                    } else {
                        write_object(bytes, preview, *f, context());
                        copy = std::make_shared<CTerrainPreview>();
                        read_object(bytes, *copy, *f, context());
                    }
                    require(copy && copy->m_image == preview.m_image &&
                                copy->m_boundary == preview.m_boundary &&
                                copy->m_color == preview.m_color && copy->m_label == preview.m_label,
                            "terrain preview round trip changed values");
                    editor::CSession image_editor;
                    image_editor.select(*copy);
                    image_editor.edit("image", CImage{});
                    require(copy->m_image.m_width == 0 && image_editor.undo() &&
                                copy->m_image == preview.m_image,
                            "terrain image replacement/undo failed");
                    image_editor.editPath("boundary", {1, 0}, asset_source.m_width - 1);
                    require(copy->m_boundary[1].m_x == asset_source.m_width - 1 && image_editor.undo() &&
                                copy->m_boundary == preview.m_boundary,
                            "terrain polygon coordinate edit/undo failed");
                }
            }
            // Round-trip each baseline through every configured illustrative codec.
            for (auto f : {&format<CLegacyText>(), &format<CBinary>(), &format<CWire>()}) {
                auto legacy_bytes = encode(baseline_from(original), *f, true, false, true);
                std::istringstream legacy_stream(legacy_bytes, std::ios::binary);
                auto migrated = decode<CBaseline>(legacy_stream, *f, true, true);
                require(encode(*materialize(*migrated), format<CText>(), true) == initial,
                        "legacy profile changed level data");
            }
            for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
                auto bytes = encode(original, *f, true);
                std::istringstream in(bytes, std::ios::binary);
                auto copy = decode<CLevel>(in, *f, true);
                validate(*copy);
                require(encode(*copy, format<CText>(), true) == initial &&
                            copy->m_terrain.front() != original.m_terrain.front() &&
                            encode(*copy, *f, true) == bytes,
                        "level round trip differs or aliases original");
                editor::CSession editor;
                editor.select(*copy);
                auto previous = copy->m_mutationRate;
                editor.edit("mutation_rate", previous + 1);
                require(copy->m_mutationRate == previous + 1, "reflection edit failed");
                editor.undo();
                require(encode(*copy, format<CText>(), true) == initial, "undo failed");
                editor.redo();
                require(copy->m_mutationRate == previous + 1, "redo failed");
            }
            auto game = new_game(name);
            if (std::string_view(name) == filenames[0]) {
                // Baseline is an inline Level, the running Level is owned.
                // Recovery must aggregate both instances of the same class.
                auto future = encode(*game, format<CText>(), false, true);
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
                recovery.m_unknownFields = UnknownFieldPolicy::PRESERVE;
                recovery.m_bPromoteUnknownProperties = true;
                recovery.m_unknownPropertyCandidates =
                    [](const CUnknownPropertySet&, const CUnknownProperty& property,
                       const CFormat&) -> memory::Vector<TypePtr> {
                    if (property.m_name == "Future rating")
                        return {integer_type<int>(), float_type<double>()};
                    return {};
                };
                std::istringstream future_input(future);
                auto graph = read_graph(future_input, format<CText>(), recovery);
                auto& restored_game = dynamic_cast<CGame&>(graph.at(0));
                auto* baseline = restored_game.m_baseline.genericData();
                auto* running = restored_game.m_pLevel->genericData();
                require(baseline && running && baseline->m_pUnknownDefinitions &&
                            baseline->m_pUnknownDefinitions == running->m_pUnknownDefinitions &&
                            baseline->m_pUnknownDefinitions->m_instanceCount == 2,
                        "embedded and owning levels did not share a recovery population");
                auto* rating = baseline->m_pUnknownDefinitions->find("Future rating");
                require(rating && rating->m_observedInstances == 2 && rating->m_pSuggestedType &&
                            rating->m_pSuggestedType->nativeType() == typeid(double),
                        "whole-level population rating inference failed");
                require(baseline->m_properties.front().m_pPromoted->get<double>() == 12 &&
                            running->m_properties.front().m_pPromoted->get<double>() == 2.5,
                        "level rating promotion failed");
                // Recovery-only fixture; never simulate or replace the live game.
            }
            require(levels().count(index) == 1 && levels().purge() == 0,
                    "baseline lease was purged");
            // A weak reference to a live object must resolve to the exact
            // shared object from the population, not a duplicate allocation.
            auto before = encode(*game, format<CText>(), false);
            std::istringstream initial_stream(before);
            auto initial_copy = decode<CGame>(initial_stream, format<CText>(), false);
            validate(*initial_copy);
            require(initial_copy->m_pTracked.lock() == initial_copy->m_creatures.front(),
                    "weak identity lost");
            require(initial_copy->m_pLandmark == initial_copy->m_pLevel->m_terrain.front(),
                    "DAG identity lost");
            require(encode(initial_copy->m_baseline, format<CText>(), true) == initial,
                    "original tree not embedded");
            auto wall = std::dynamic_pointer_cast<CWall>(initial_copy->m_pLandmark);
            editor::CSession alias_editor;
            alias_editor.select(*wall);
            alias_editor.edit("hp", 99);
            require(static_cast<CWall&>(*initial_copy->m_pLevel->m_terrain.front()).m_hp == 99,
                    "DAG edit did not propagate");
            alias_editor.undo();
            initial_copy.reset();
            advance(*game, 400);
            auto check_ecology = [&] {
                require(std::any_of(game->m_creatures.begin(), game->m_creatures.end(),
                                    [](const auto& c) { return hunter(*c); }) &&
                            std::any_of(game->m_creatures.begin(), game->m_creatures.end(),
                                        [](const auto& c) { return !hunter(*c); }) &&
                            game->m_nextId > original.m_grazerStart + original.m_hunterStart + 1,
                        "sample ecology did not sustain both species and reproduce");
            };
            check_ecology();
            // Reconstruct each codec directly from the live checkpoint, rather than
            // decoding an intermediate Binary copy three times. The CLI tests
            // consume these exact checked bytes in fresh processes.
            std::vector<std::shared_ptr<CGame>> standalone_replays;
            for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
                auto bytes = encode(*game, *f, false);
                std::istringstream in(bytes, std::ios::binary);
                auto resumed = decode<CGame>(in, *f, false);
                validate(*resumed);
                require(encode(*resumed, *f, false, true) == encode(*game, *f, false, true),
                        "save round trip differs");
                require(resumed->m_pLandmark == resumed->m_pLevel->m_terrain.front(), "DAG identity lost");
                check_target_aliases(*game, *resumed);
                if (checkpoints) {
                    const char* extension = f == &format<CText>()     ? ".save"
                                            : f == &format<CBinary>() ? ".bin"
                                                                     : ".wire";
                    write_new(*checkpoints / "saves" /
                                  (fs::path(name).stem().string() + "-400" + extension),
                              bytes);
                } else {
                    standalone_replays.push_back(std::move(resumed));
                }
            }
            advance(*game, 100);
            if (checkpoints)
                save(*checkpoints / (fs::path(name).stem().string() + "-direct.bin"), *game, false);
            check_ecology();
            if (!checkpoints) {
                const auto expected = encode(*game, format<CBinary>(), false, true);
                for (auto& resumed : standalone_replays) {
                    advance(*resumed, 100);
                    require(encode(*resumed, format<CBinary>(), false, true) == expected,
                            "resumed simulation diverged");
                }
            }
            require(encode(original, format<CText>(), true) == initial, "simulation changed level");
            display(*game->m_pLevel, game.get());
        }
        require(levels().count(index) == 0 && levels().purge() == 1 && !levels().resident(index),
                "unused level was not purged");
    }
    std::cout << "ALife reflection, retention and deterministic replay PASS\n";
}
} // namespace alife
