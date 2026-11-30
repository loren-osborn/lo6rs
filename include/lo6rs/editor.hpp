/** @file
 * @brief Backend-independent editing sessions, navigation and overrides.
 *
 * The editor operates through reflection and property views; UI backends are
 * injected and are not dependencies of the core data model.
 */
#pragma once
#include <lo6rs/lists.hpp>
#include <lo6rs/property_view.hpp>
#include <sstream>
namespace lo6rs::editor {
class Session;
class Backend {
public:
    virtual ~Backend() = default;
    virtual void present(Session&) = 0;
    // A UI-independent editor may use the backend's common text prompt.
    // Returning no value means cancel or unavailable; an immediate-mode UI
    // can instead provide its normal inline serialized-value control.
    virtual std::optional<std::string> prompt(const CProperty&, std::string_view) {
        return std::nullopt;
    }
    virtual std::optional<std::string> prompt_inferred(const ReflectedPropertyView&,
                                                       std::string_view) {
        return std::nullopt;
    }
};
class EditorRegistry {
public:
    using Editor = std::function<bool(Session&, Backend&, const CProperty&)>;
    using CompositeControl =
        std::function<std::optional<std::vector<std::any>>(const Session&, Backend&)>;
    struct Composite {
        const CClassInfo* owner;
        Name name;
        std::vector<const CProperty*> components;
        CompositeControl control;
    };

private:
    struct Entry {
        const CProperty* property;
        TypePtr type;
        std::optional<std::type_index> backend;
        Editor editor;
    };
    memory::Vector<Entry> entries_;
    memory::Vector<Composite> composites_;
    void add(const CProperty* p, TypePtr type, std::optional<std::type_index> ui, Editor editor) {
        if ((!p && !type) || !editor)
            throw std::invalid_argument("invalid editor registration");
        for (auto& e : entries_)
            if (e.property == p && e.backend == ui && (p || (e.type && e.type->equals(*type))))
                throw std::invalid_argument("duplicate editor override");
        entries_.push_back({p, std::move(type), ui, std::move(editor)});
    }

public:
    // Register a logical control over explicitly named native properties.
    // Hidden components are permitted; non-editable components never are.
    void composite(const CClassInfo& cls, Name name, std::vector<std::string> components,
                   CompositeControl control = {}) {
        name.validate();
        if (components.empty())
            throw std::invalid_argument("empty composite editor");
        for (auto p : cls.properties())
            if (p->name().programmatic == name.programmatic)
                throw std::invalid_argument("composite name collides with property");
        for (auto& c : composites_)
            if ((cls.is_a(*c.owner) || c.owner->is_a(cls)) &&
                c.name.programmatic == name.programmatic)
                throw std::invalid_argument("duplicate composite editor");
        Composite c{&cls, std::move(name), {}, std::move(control)};
        for (auto& key : components) {
            auto& p = cls.property(key);
            if (p.presentation() == PropertyPresentation::non_editable ||
                std::find(c.components.begin(), c.components.end(), &p) != c.components.end())
                throw std::invalid_argument("invalid composite component");
            c.components.push_back(&p);
        }
        composites_.push_back(std::move(c));
    }
    std::vector<Composite> composites(const CClassInfo& cls) const {
        std::vector<Composite> result;
        for (auto& c : composites_)
            if (cls.is_a(*c.owner))
                result.push_back(c);
        return result;
    }
    void property(const CProperty& p, Editor e) {
        add(&p, {}, std::nullopt, std::move(e));
    }
    template <class UI>
        requires std::derived_from<UI, Backend>
    void property_for(const CProperty& p, Editor e) {
        add(&p, {}, typeid(UI), std::move(e));
    }
    void type(TypePtr t, Editor e) {
        add(nullptr, std::move(t), std::nullopt, std::move(e));
    }
    template <class UI>
        requires std::derived_from<UI, Backend>
    void type_for(TypePtr t, Editor e) {
        add(nullptr, std::move(t), typeid(UI), std::move(e));
    }
    bool resolve(Session& s, Backend& b, const CProperty& p) const {
        // Snapshot matching callbacks before dispatch. Decline must not mutate
        // the object; handled includes a deliberate cancellation.
        std::array<Editor, 4> candidates;
        for (auto& e : entries_) {
            if (e.backend && *e.backend != typeid(b))
                continue;
            if (e.property) {
                if (e.property != &p)
                    continue;
                candidates[e.backend ? 0 : 1] = e.editor;
            } else if (e.type->equals(p.type()))
                candidates[e.backend ? 2 : 3] = e.editor;
        }
        for (auto& editor : candidates)
            if (editor && editor(s, b, p))
                return true;
        return false;
    }
};
struct Field {
    Name name;
    const CType* type;
    std::any value;
    PropertyPresentation presentation = PropertyPresentation::normal;
    bool inferred = false;
    TypePtr type_owner{}; // retain provisional descriptors in field snapshots
    bool dynamic = false;
};
class Session {
    ObjectView selected_;
    memory::Vector<ObjectView> navigation_;
    memory::UnorderedMap<std::string, ObjectView> objects_;
    memory::Vector<std::shared_ptr<CObject>> owned_;
    struct Change {
        ObjectView object;
        const CProperty* property;
        std::any before, after;
        std::string generic_key{};
        bool generic_structure = false;
        bool dynamic_structure = false;
    };
    using Batch = memory::Vector<Change>;
    memory::Vector<Batch> undo_, redo_;
    Batch pending_;
    bool grouping_ = false, applying_ = false;
    struct MutationScope {
        bool& flag;
        explicit MutationScope(bool& active) : flag(active) {
            if (flag)
                throw std::logic_error("reentrant editor mutation");
            flag = true;
        }
        ~MutationScope() {
            flag = false;
        }
    };
    Backend* backend_{};
    EditorRegistry* editors_{};
    const serialization::Format* readable_{};
    std::any application_context_;
    std::any format_state_;
    static const serialization::Format* select_readable(const serialization::Format* requested) {
        const serialization::Format* first = nullptr;
        for (auto f : serialization::formats())
            if (f->human_readable) {
                if (requested == f)
                    return f;
                if (!first || f == &serialization::format<serialization::Text>())
                    first = f;
            }
        if (requested)
            throw std::invalid_argument("editor format must be configured and human-readable");
        return first;
    }
    const serialization::Format& readable_format() const {
        if (!readable_)
            throw serialization::Error("no configured human-readable editor format");
        return *readable_;
    }
    serialization::Context context() const {
        serialization::Context c;
        c.format_state = format_state_;
        for (auto& [id, v] : objects_)
            if (v.alive()) {
                if (v.read_only())
                    c.bind(id, v.read());
                else
                    c.bind(id, v.get());
            }
        return c;
    }
    const CProperty& property(std::string_view n) const {
        auto& p = inspect().class_info().property(n);
        if (p.presentation() == PropertyPresentation::hidden)
            throw std::invalid_argument("hidden property");
        return p;
    }
    ReflectedPropertyView reflected(std::string_view name) const {
        auto p = reflected_property(selected_, name);
        if (p.presentation() == PropertyPresentation::hidden)
            throw std::invalid_argument("hidden property");
        return p;
    }
    void require_editable(const CProperty& p, bool composite = false) const {
        (void)selected();
        if (p.presentation() == PropertyPresentation::non_editable ||
            (!composite && p.presentation() == PropertyPresentation::hidden))
            throw std::invalid_argument("non-editable property");
    }
    EditorRegistry::Composite composite_named(std::string_view name) const {
        for (auto& c : composites())
            if (c.name.programmatic == name)
                return c;
        throw std::out_of_range("unknown composite editor");
    }
    static void assign_transaction(const CProperty& p, CObject& o, const std::any& next,
                                   const std::any& before) {
        try {
            p.assign(o, next);
        } catch (...) {
            try {
                p.restore(o, before);
            } catch (...) {
                throw std::runtime_error("editor rollback failed: native assignment threw");
            }
            throw;
        }
    }
    using GenericSnapshot = serialization::GenericSnapshot;
    static GenericSnapshot generic_snapshot(const CObject& object) {
        return serialization::generic_snapshot(object);
    }
    static void replace_generic(CObject& object, const std::any& value) {
        serialization::replace_generic_snapshot(object,
                                                std::any_cast<const GenericSnapshot&>(value));
    }
    static std::any snapshot(const Change& c) {
        auto& o = c.object.get();
        if (c.property)
            return c.property->type().copy_value(c.property->address(o));
        if (c.generic_structure)
            return generic_snapshot(o);
        if (c.dynamic_structure)
            return o.dynamic_snapshot();
        for (auto& field : o.generic_properties())
            if (field.key == std::string_view(c.generic_key))
                return field;
        throw std::out_of_range("unknown generic property");
    }
    static void apply(const Change& c, const std::any& value, const std::any& current) {
        auto& o = c.object.get();
        if (c.property)
            assign_transaction(*c.property, o, value, current);
        else if (c.generic_structure)
            replace_generic(o, value);
        else if (c.dynamic_structure)
            o.set_dynamic_properties(std::any_cast<const DynamicPropertyBag&>(value));
        else
            o.replace_generic_property(std::any_cast<const serialization::GenericProperty&>(value));
    }
    // Undo a batch in reverse edit order; redo in forward order. Preserve
    // actual pre-operation values if a later change fails (native code may
    // have changed an object since the history entry was recorded).
    static void apply_batch(const Batch& batch, bool forward) {
        struct Applied {
            std::size_t index;
            std::any previous;
        };
        memory::Vector<Applied> applied;
        applied.reserve(batch.size());
        for (auto& c : batch)
            (void)c.object.get();
        try {
            for (std::size_t k = 0; k < batch.size(); ++k) {
                auto i = forward ? k : batch.size() - 1 - k;
                auto& c = batch[i];
                auto previous = snapshot(c);
                apply(c, forward ? c.after : c.before, previous);
                applied.push_back({i, std::move(previous)});
            }
        } catch (...) {
            try {
                for (auto i = applied.rbegin(); i != applied.rend(); ++i) {
                    auto& c = batch[i->index];
                    auto current = snapshot(c);
                    apply(c, i->previous, current);
                }
            } catch (...) {
                throw std::runtime_error("editor batch rollback failed");
            }
            throw;
        }
    }
    template <class Apply> void record(Change change, Apply&& apply_edit) {
        MutationScope scope(applying_);
        if (grouping_) {
            pending_.reserve(pending_.size() + 1);
            std::invoke(std::forward<Apply>(apply_edit), std::as_const(change));
            pending_.push_back(std::move(change));
        } else {
            Batch batch;
            batch.reserve(1);
            undo_.reserve(undo_.size() + 1);
            std::invoke(std::forward<Apply>(apply_edit), std::as_const(change));
            batch.push_back(std::move(change));
            undo_.push_back(std::move(batch));
            redo_.clear();
        }
    }
    void require_no_group() const {
        if (applying_)
            throw std::logic_error("reentrant editor mutation");
        if (grouping_)
            throw std::logic_error("operation not supported inside editor transaction");
    }
    void commit(const CProperty& p, std::any next, bool composite = false) {
        require_editable(p, composite);
        auto& o = selected();
        auto before = p.type().copy_value(p.address(o));
        Change change{selected_, &p, std::move(before), std::move(next)};
        // Snapshot and reserve before mutation; the callback uses the values
        // owned by the history entry, without an additional retaining copy.
        record(std::move(change),
               [&](const Change& edit) { assign_transaction(p, o, edit.after, edit.before); });
    }
    void edit_value(const ReflectedPropertyView& p, std::any next) {
        if (auto native = p.native_property())
            commit(*native, std::move(next));
        else if (p.dynamic()) {
            auto before = selected().dynamic_snapshot();
            auto after = before;
            after.set(p.name().programmatic, next);
            commit_dynamic_structure(std::move(before), std::move(after));
        } else
            edit_promoted(p.name().programmatic, next);
    }
    template <class Edit>
    static std::any transform_path(const CType& type, const std::any& value,
                                   std::span<const std::size_t> path, const Edit& edit) {
        if (path.empty())
            return edit(type, value);
        auto element = type.element_type();
        if (!element)
            throw std::invalid_argument("not a collection");
        auto items = type.elements(value);
        auto& item = items.at(path.front());
        item = transform_path(*element, item, path.subspan(1), edit);
        return type.compose(items);
    }
    template <class Edit>
    void modify_path(std::string_view name, std::span<const std::size_t> path, const Edit& edit) {
        (void)selected();
        auto p = reflected(name);
        edit_value(p, transform_path(p.type(), p.boxed(), path, edit));
    }
    std::pair<const CType*, const void*> locate_path(std::string_view name,
                                                     std::span<const std::size_t> path) const {
        auto p = reflected(name);
        auto type = &p.type();
        auto value = p.address();
        for (auto i : path) {
            auto element = type->element_type();
            if (!element)
                throw std::invalid_argument("not a collection");
            value = type->element_address(value, i);
            type = element;
        }
        return {type, value};
    }
    static void require_end(std::istream& in) {
        in >> std::ws;
        if (in.peek() != EOF)
            throw serialization::Error("trailing edit input");
    }
    void commit_generic_structure(GenericSnapshot before, GenericSnapshot after) {
        auto& object = selected();
        Change change{selected_, nullptr, std::move(before), std::move(after), {}, true};
        record(std::move(change), [&](const Change& edit) { replace_generic(object, edit.after); });
    }

    void commit_dynamic_structure(DynamicPropertyBag before, DynamicPropertyBag after) {
        auto& object = selected();
        Change change{selected_, nullptr, std::move(before), std::move(after), {}, false, true};
        record(std::move(change), [&](const Change& edit) {
            object.set_dynamic_properties(std::any_cast<const DynamicPropertyBag&>(edit.after));
        });
    }

public:
    explicit Session(Backend* backend = nullptr, EditorRegistry* editors = nullptr,
                     const serialization::Format* readable = nullptr)
        : backend_(backend), editors_(editors), readable_(select_readable(readable)) {}
    // Only reflected edits are transactional. User callbacks must not make
    // untracked native changes; selecting other live objects is permitted.
    template <class Edit> void transaction(Edit&& edit) {
        require_no_group();
        undo_.reserve(undo_.size() + 1);
        grouping_ = true;
        try {
            std::invoke(std::forward<Edit>(edit), *this);
        } catch (...) {
            grouping_ = false;
            try {
                MutationScope scope(applying_);
                apply_batch(pending_, false);
            } catch (...) {
                pending_.clear();
                throw std::runtime_error("editor transaction rollback failed");
            }
            pending_.clear();
            throw;
        }
        grouping_ = false;
        if (!pending_.empty()) {
            undo_.push_back(std::move(pending_));
            pending_.clear();
            redo_.clear();
        }
    }
    std::any& application_context() noexcept {
        return application_context_;
    }
    const std::any& application_context() const noexcept {
        return application_context_;
    }
    // Consumer-supplied shared document codec state, not editor UI context.
    std::any& format_state() noexcept {
        return format_state_;
    }
    const std::any& format_state() const noexcept {
        return format_state_;
    }
    bool try_specialized_editor(std::string_view name, Backend& backend) {
        auto p = reflected(name);
        (void)selected();
        if (auto native = p.native_property()) {
            require_editable(*native);
            return editors_ && editors_->resolve(*this, backend, *native);
        }
        return false; // a provisional field has no native CProperty
    }
    bool edit_interactively(std::string_view name, Backend& backend) {
        if (try_specialized_editor(name, backend))
            return true;
        auto p = reflected(name);
        auto current = text(name);
        auto input = p.native_property() ? backend.prompt(*p.native_property(), current)
                                         : backend.prompt_inferred(p, current);
        if (!input)
            return false;
        edit_text(name, *input);
        return true;
    }
    bool edit_interactively(std::string_view name) {
        if (!backend_)
            throw std::logic_error("no editor backend");
        return edit_interactively(name, *backend_);
    }
    void present() {
        if (!backend_)
            throw std::logic_error("no editor backend");
        backend_->present(*this);
    }
    void present(Backend& backend) {
        backend.present(*this);
    }
    void bind_view(std::string id, ObjectView view) {
        auto& o = view.read();
        if (id.empty())
            throw std::invalid_argument("empty object identity");
        if (auto i = objects_.find(id); i != objects_.end() && i->second.alive())
            throw std::invalid_argument("duplicate object identity");
        for (auto& [key, v] : objects_)
            if (v.alive() && v.identity() == &o)
                throw std::invalid_argument("object already bound");
        objects_.insert_or_assign(std::move(id), view);
    }
    void bind(std::string id, CObject& o) {
        bind_view(std::move(id), ObjectView(o));
    }
    void bind(std::string id, const CObject& o) {
        bind_view(std::move(id), ObjectView(o));
    }
    std::vector<std::string> object_names() const {
        std::vector<std::string> result;
        for (auto& [id, v] : objects_)
            if (v.alive())
                result.push_back(id);
        std::sort(result.begin(), result.end());
        return result;
    }
    CObject& create(std::string_view class_name, std::string id) {
        require_no_group();
        for (auto cls : class_registry())
            if (cls->name().programmatic == class_name) {
                auto obj = memory::share(cls->create());
                owned_.reserve(owned_.size() + 1);
                bind(std::move(id), *obj);
                owned_.push_back(std::move(obj));
                select(*owned_.back());
                return *owned_.back();
            }
        throw std::out_of_range("unknown class");
    }
    // Copies declared, dynamic and preserved generic values, not unregistered native state
    // or referred-to objects. Opaque graph IDs still require original graph context.
    CObject& duplicate(std::string id) {
        require_no_group();
        auto& source = inspect();
        const auto* recovered = source.generic_data();
        auto obj =
            memory::share(recovered && recovered->unknown_class_name && recovered->unknown_base
                              ? ::lo6rs::detail::make_unknown(*recovered->unknown_base)
                              : source.class_info().create());
        for (auto p : source.class_info().properties()) {
            auto v = p->type().copy_value(p->address(source));
            p->assign(*obj, v);
        }
        if (auto data = source.generic_data())
            obj->replace_generic_data(std::make_unique<serialization::GenericData>(*data));
        obj->set_dynamic_properties(source.dynamic_snapshot());
        owned_.reserve(owned_.size() + 1);
        bind(std::move(id), *obj);
        owned_.push_back(std::move(obj));
        select(*owned_.back());
        return *owned_.back();
    }
    std::vector<std::pair<std::int32_t, Name>> list_choices(std::string_view n) const {
        auto& t = property(n).type();
        if (t.kind() != TypeKind::list_item)
            throw std::invalid_argument("not a list reference");
        auto list = t.target_list();
        std::vector<std::pair<std::int32_t, Name>> result;
        for (auto id : list->ids())
            result.emplace_back(id, list->item_name(id));
        return result;
    }
    void choose_list_item(std::string_view n, std::int32_t id) {
        auto& p = property(n);
        commit(p, p.type().list_value(id));
    }
    std::vector<std::string> object_choices(std::string_view n) const {
        auto& t = property(n).type();
        if (t.kind() != TypeKind::pointer || !t.class_accessor())
            throw std::invalid_argument("not an object reference");
        std::vector<std::string> result;
        for (auto& [id, v] : objects_)
            if (v.alive() && (!v.read_only() || t.pointee_const()) &&
                v.read().class_info().is_a(*t.referenced_class()))
                result.push_back(id);
        std::sort(result.begin(), result.end());
        return result;
    }
    void choose_object(std::string_view n, std::optional<std::string_view> id) {
        auto& p = property(n);
        if (!id) {
            commit(p, p.type().object_value(nullptr));
            return;
        }
        auto& v = objects_.at(std::string(*id));
        commit(p, p.type().object_value(&v.read(), v.read_only()));
    }
    void select_view(ObjectView view) {
        (void)view.read();
        if (selected_.alive())
            navigation_.push_back(selected_);
        selected_ = view;
    }
    void select(CObject& o) {
        select_view(ObjectView(o));
    }
    void select(const CObject& o) {
        select_view(ObjectView(o));
    }
    void select(std::string_view id) {
        select_view(objects_.at(std::string(id)));
    }
    CObject& selected() const {
        return selected_.get();
    }
    const CObject& inspect() const {
        return selected_.read();
    }
    bool read_only() const noexcept {
        return selected_.read_only();
    }
    bool back() {
        while (!navigation_.empty()) {
            auto v = navigation_.back();
            navigation_.pop_back();
            if (v.alive()) {
                selected_ = v;
                return true;
            }
        }
        return false;
    }
    std::vector<Field> fields() const {
        std::vector<Field> v;
        for (auto& p : reflected_properties(selected_))
            if (p.presentation() != PropertyPresentation::hidden)
                v.push_back({p.name(), &p.type(), p.boxed(), p.presentation(), p.inferred(),
                             p.type_descriptor(), p.dynamic()});
        return v;
    }
    bool editable(std::string_view name) const {
        return !read_only() && reflected(name).presentation() == PropertyPresentation::normal;
    }
    std::vector<EditorRegistry::Composite> composites() const {
        return editors_ ? editors_->composites(inspect().class_info())
                        : std::vector<EditorRegistry::Composite>{};
    }
    std::vector<std::string> composite_text(std::string_view name) const {
        std::vector<std::string> result;
        for (auto p : composite_named(name).components) {
            std::ostringstream out;
            p->type().write(out, p->address(inspect()), readable_format(), context());
            result.push_back(out.str());
        }
        return result;
    }
    // All components are staged before mutation. Application validation may
    // inspect the completed state and throw to roll back the entire operation.
    void edit_composite(std::string_view name, const std::vector<std::any>& values,
                        const std::function<void()>& validate = {}) {
        auto c = composite_named(name);
        (void)selected();
        if (values.size() != c.components.size())
            throw std::invalid_argument("wrong composite component count");
        for (std::size_t i = 0; i < values.size(); ++i)
            c.components[i]->type().validate_boxed(values[i]);
        transaction([&](Session&) {
            for (std::size_t i = 0; i < values.size(); ++i)
                commit(*c.components[i], values[i], true);
            if (validate)
                validate();
        });
    }
    void edit_composite_text(std::string_view name, std::istream& input,
                             const std::function<void()>& validate = {}) {
        auto c = composite_named(name);
        (void)selected();
        std::vector<std::any> values;
        for (auto p : c.components)
            values.push_back(
                p->type().read_value(input, p->address(inspect()), readable_format(), context()));
        require_end(input);
        edit_composite(name, values, validate);
    }
    bool edit_composite_interactively(std::string_view name, Backend& backend) {
        auto c = composite_named(name);
        (void)selected();
        if (c.control) {
            auto values = c.control(*this, backend);
            if (!values)
                return false;
            edit_composite(name, *values);
            return true;
        }
        auto current = composite_text(name);
        std::vector<std::any> values;
        for (std::size_t i = 0; i < c.components.size(); ++i) {
            auto p = c.components[i];
            auto input = backend.prompt(*p, current[i]);
            if (!input)
                return false;
            std::istringstream in(*input);
            values.push_back(
                p->type().read_value(in, p->address(inspect()), readable_format(), context()));
            require_end(in);
        }
        edit_composite(name, values);
        return true;
    }
    const auto& generic_fields() const {
        return inspect().generic_properties();
    }
    void edit_generic_text(std::string_view key, std::string_view value) {
        auto& object = selected();
        auto data = object.generic_data();
        if (!data)
            throw std::out_of_range("unknown generic property");
        auto& f = serialization::generic_format(data->format);
        serialization::require_opaque_context(*data, f, context());
        auto item = std::find_if(data->properties.begin(), data->properties.end(),
                                 [&](auto& p) { return p.key == std::string_view(key); });
        if (item == data->properties.end())
            throw std::out_of_range("unknown generic property");
        auto next = *item;
        next.value = serialization::parse_generic_value(value, f, context());
        next.promoted.reset();
        Change change{selected_, nullptr, *item, std::move(next), std::string(key)};
        record(std::move(change), [&](const Change& edit) {
            object.replace_generic_property(
                std::any_cast<const serialization::GenericProperty&>(edit.after));
        });
    }
    void edit_promoted(std::string_view key, const std::any& value) {
        auto& object = selected();
        auto data = object.generic_data();
        if (!data)
            throw std::out_of_range("unknown generic property");
        auto item = std::find_if(data->properties.begin(), data->properties.end(),
                                 [&](auto& p) { return p.key == key; });
        if (item == data->properties.end())
            throw std::out_of_range("unknown generic property");
        auto& f = serialization::generic_format(data->format);
        auto options = context();
        serialization::require_opaque_context(*data, f, options);
        auto next = serialization::edited_promoted_property(*item, f, value, options);
        Change change{selected_, nullptr, *item, std::move(next), std::string(key)};
        record(std::move(change), [&](const Change& edit) {
            object.replace_generic_property(
                std::any_cast<const serialization::GenericProperty&>(edit.after));
        });
    }
    // Explicit structural edits do not infer or modify opaque object references.
    void add_generic_text(std::string key, std::string_view value) {
        auto& object = selected();
        auto before = generic_snapshot(object);
        auto after = serialization::with_generic_added(object, key, value, readable_, context());
        commit_generic_structure(std::move(before), std::move(after));
    }
    void erase_generic(std::string_view key) {
        auto before = generic_snapshot(selected());
        auto after = serialization::with_generic_erased(selected(), key);
        commit_generic_structure(std::move(before), std::move(after));
    }
    void add_dynamic(std::string_view key, std::string_view tag, const std::any& value) {
        auto before = selected().dynamic_snapshot();
        auto after = before;
        after.add(key, tag, value);
        commit_dynamic_structure(std::move(before), std::move(after));
    }
    void rename_dynamic(std::string_view key, std::string_view replacement) {
        auto before = selected().dynamic_snapshot();
        auto after = before;
        after.rename(key, replacement);
        commit_dynamic_structure(std::move(before), std::move(after));
    }
    void erase_dynamic(std::string_view key) {
        auto before = selected().dynamic_snapshot();
        auto after = before;
        after.erase(key);
        commit_dynamic_structure(std::move(before), std::move(after));
    }
    std::string text(std::string_view n) const {
        auto p = reflected(n);
        std::ostringstream s;
        p.type().write(s, p.address(), readable_format(), context());
        return s.str();
    }
    void edit(std::string_view n, std::any next) {
        edit_value(reflected(n), std::move(next));
    }
    void edit_text(std::string_view n, std::string_view value) {
        (void)selected();
        auto p = reflected(n);
        std::istringstream s{std::string(value)};
        auto next = p.type().read_value(s, p.address(), readable_format(), context());
        s >> std::ws;
        if (s.peek() != EOF)
            throw serialization::Error("trailing edit input");
        edit_value(p, std::move(next));
    }
    void reset(std::string_view n) {
        auto p = reflected(n);
        if (p.inferred())
            throw std::invalid_argument("inferred property has no authoritative default");
        edit_value(p, p.type().default_value());
    }
    std::any bitfield_value(std::string_view n, std::string_view member) const {
        auto p = reflected(n);
        return p.type().bitfield_get(p.boxed(), member);
    }
    void edit_bitfield(std::string_view n, std::string_view member, const std::any& next) {
        (void)selected();
        auto p = reflected(n);
        edit_value(p, p.type().bitfield_set(p.boxed(), member, next));
    }
    void edit_bitfield_text(std::string_view n, std::string_view member, std::string_view text) {
        auto p = reflected(n);
        auto& field = p.type().bitfield_member(member);
        std::istringstream in{std::string(text)};
        auto next = field.type->read_default(in, readable_format(), context());
        require_end(in);
        edit_bitfield(n, member, next);
    }
    void set_map_entry(std::string_view n, const std::any& key, const std::any& value) {
        (void)selected();
        auto p = reflected(n);
        edit_value(p, p.type().map_set(p.boxed(), key, value));
    }
    void erase_map_entry(std::string_view n, const std::any& key) {
        (void)selected();
        auto p = reflected(n);
        edit_value(p, p.type().map_erase(p.boxed(), key));
    }
    void rename_map_key(std::string_view n, const std::any& old_key, const std::any& new_key) {
        (void)selected();
        auto p = reflected(n);
        edit_value(p, p.type().map_rename(p.boxed(), old_key, new_key));
    }
    void edit_path(std::string_view n, std::span<const std::size_t> path, const std::any& next) {
        modify_path(n, path,
                    [&](const CType& type, const std::any&) { return type.copy_boxed(next); });
    }
    void edit_path(std::string_view n, std::initializer_list<std::size_t> path,
                   const std::any& next) {
        edit_path(n, std::span<const std::size_t>(path.begin(), path.size()), next);
    }
    void edit_element(std::string_view n, std::size_t index, const std::any& next) {
        edit_path(n, {index}, next);
    }
    void insert_path(std::string_view n, std::span<const std::size_t> path, std::size_t index,
                     const std::any& next) {
        modify_path(n, path, [&](const CType& type, const std::any& value) {
            auto items = type.elements(value);
            if (index > items.size())
                throw std::out_of_range("collection index");
            items.insert(items.begin() + index, type.element_type()->copy_boxed(next));
            return type.compose(items);
        });
    }
    void insert_path(std::string_view n, std::initializer_list<std::size_t> path, std::size_t index,
                     const std::any& next) {
        insert_path(n, std::span<const std::size_t>(path.begin(), path.size()), index, next);
    }
    void erase_path(std::string_view n, std::span<const std::size_t> path, std::size_t index) {
        modify_path(n, path, [&](const CType& type, const std::any& value) {
            auto items = type.elements(value);
            if (index >= items.size())
                throw std::out_of_range("collection index");
            items.erase(items.begin() + index);
            return type.compose(items);
        });
    }
    void erase_path(std::string_view n, std::initializer_list<std::size_t> path,
                    std::size_t index) {
        erase_path(n, std::span<const std::size_t>(path.begin(), path.size()), index);
    }
    void insert_element(std::string_view n, std::size_t index, const std::any& next) {
        insert_path(n, {}, index, next);
    }
    void erase_element(std::string_view n, std::size_t index) {
        erase_path(n, {}, index);
    }
    void insert_default(std::string_view n, std::size_t index) {
        auto p = reflected(n);
        if (p.inferred())
            throw std::invalid_argument("inferred property has no authoritative element default");
        auto element = p.type().element_type();
        if (!element)
            throw std::invalid_argument("not a collection");
        insert_element(n, index, element->default_value());
    }
    void edit_path_text(std::string_view n, std::span<const std::size_t> path,
                        std::string_view text) {
        (void)selected();
        auto [type, value] = locate_path(n, path);
        std::istringstream in{std::string(text)};
        auto next = type->read_value(in, value, readable_format(), context());
        require_end(in);
        edit_path(n, path, next);
    }
    void insert_path_text(std::string_view n, std::span<const std::size_t> path, std::size_t index,
                          std::string_view text) {
        (void)selected();
        auto [type, value] = locate_path(n, path);
        (void)value;
        auto element = type->element_type();
        if (!element)
            throw std::invalid_argument("not a collection");
        std::istringstream in{std::string(text)};
        auto next = element->read_default(in, readable_format(), context());
        require_end(in);
        insert_path(n, path, index, next);
    }
    void follow_path(std::string_view n, std::span<const std::size_t> path) {
        auto& p = property(n);
        auto type = &p.type();
        auto value = p.address(inspect());
        for (auto index : path) {
            if (!type->element_type())
                throw std::invalid_argument("not a collection");
            value = type->element_address(value, index);
            type = type->element_type();
        }
        auto target = type->object_target(value);
        if (!target)
            throw std::invalid_argument("no object reference");
        for (auto& [id, v] : objects_)
            if (v.alive() && v.identity() == target) {
                if (read_only() || p.presentation() != PropertyPresentation::normal ||
                    type->pointee_const() || v.read_only())
                    select(v.read());
                else
                    select_view(v);
                return;
            }
        if (type->can_follow_unbound_object()) {
            if (read_only() || p.presentation() != PropertyPresentation::normal ||
                type->pointee_const())
                select(*target);
            else
                select(*const_cast<CObject*>(target));
            return;
        }
        throw std::invalid_argument("reference is not a bound live object");
    }
    void follow_path(std::string_view n, std::initializer_list<std::size_t> path) {
        follow_path(n, std::span<const std::size_t>(path.begin(), path.size()));
    }
    void follow(std::string_view n) {
        follow_path(n, {});
    }
    // History snapshots are owning values (including retaining resource indices).
    void clear_history() {
        require_no_group();
        undo_.clear();
        redo_.clear();
    }
    bool undo() {
        require_no_group();
        MutationScope scope(applying_);
        if (undo_.empty())
            return false;
        redo_.reserve(redo_.size() + 1);
        apply_batch(undo_.back(), false);
        redo_.push_back(std::move(undo_.back()));
        undo_.pop_back();
        return true;
    }
    bool redo() {
        require_no_group();
        MutationScope scope(applying_);
        if (redo_.empty())
            return false;
        undo_.reserve(undo_.size() + 1);
        apply_batch(redo_.back(), true);
        undo_.push_back(std::move(redo_.back()));
        redo_.pop_back();
        return true;
    }
    std::any invoke(std::string_view n, const std::vector<std::any>& args) {
        require_no_group();
        auto& o = inspect();
        auto& m = o.class_info().method(n);
        return read_only() ? m.invoke(o, args) : m.invoke(selected(), args);
    }
    std::string invoke_text(std::string_view n, std::istream& input) {
        auto& m = inspect().class_info().method(n);
        std::vector<std::any> args;
        auto c = context();
        auto& f = readable_format();
        for (auto& p : m.parameters()) {
            if (p.passing == Passing::mutable_reference)
                throw std::invalid_argument(
                    "text method editor cannot supply native mutable reference");
            args.push_back(p.type->read_default(input, f, c));
        }
        input >> std::ws;
        if (input.peek() != EOF)
            throw std::invalid_argument("trailing method input");
        auto result = invoke(n, args);
        if (m.return_passing() != Passing::value)
            result = m.return_type().copy_reference(result,
                                                    m.return_passing() == Passing::const_reference);
        std::ostringstream out;
        m.return_type().write_value(out, result, f, c);
        return out.str();
    }
};
// Shared semantic commands. A terminal backend can expose the command model;
// graphical backends may also perform typed edits using their own widgets.
struct CommandResult {
    bool keep_open = true;
    std::string message;
};
class CommandModel {
    Session& session_;
    Backend* backend_;
    static std::size_t index_token(std::string_view token) {
        std::size_t index{};
        auto r = std::from_chars(token.data(), token.data() + token.size(), index);
        if (r.ec != std::errc{} || r.ptr != token.data() + token.size())
            throw std::invalid_argument("invalid path index");
        return index;
    }
    static std::vector<std::size_t> path_token(std::string_view token) {
        std::vector<std::size_t> path;
        if (token == ".")
            return path;
        while (true) {
            auto slash = token.find('/');
            path.push_back(index_token(token.substr(0, slash)));
            if (slash == std::string_view::npos)
                return path;
            token.remove_prefix(slash + 1);
        }
    }

public:
    explicit CommandModel(Session& s, Backend* backend = nullptr)
        : session_(s), backend_(backend) {}
    std::vector<std::string> rows() const {
        std::vector<std::string> lines{std::string(session_.inspect().class_info().name().human)};
        for (auto& f : session_.fields()) {
            std::string line =
                std::string(f.name.programmatic) + " (" + std::string(f.name.human) + ") = ";
            try {
                line += session_.text(f.name.programmatic);
            } catch (const std::exception&) {
                line += "<unavailable>";
            }
            if (f.presentation == PropertyPresentation::non_editable)
                line += " [non-editable]";
            if (f.inferred)
                line += " [inferred]";
            lines.push_back(std::move(line));
        }
        for (auto& c : session_.composites()) {
            std::string line =
                std::string(c.name.programmatic) + " (" + std::string(c.name.human) + ") =";
            try {
                for (auto& value : session_.composite_text(c.name.programmatic))
                    line += " " + value;
            } catch (const std::exception&) {
                line += " <unavailable>";
            }
            lines.push_back(std::move(line));
        }
        for (auto& field : session_.generic_fields())
            if (!field.promoted)
                lines.push_back("Unknown " + std::string(field.key) + " = " + field.value.render());
        std::string objects = "Objects:";
        for (auto& id : session_.object_names())
            objects += " " + id;
        lines.push_back(std::move(objects));
        for (auto list : list_registry()) {
            std::string row = "List " + std::string(list->name().human) + ":";
            for (auto id : list->ids())
                row += " " + list->item_name(id).human;
            lines.push_back(std::move(row));
        }
        std::string methods = "Methods:";
        for (auto m : session_.inspect().class_info().methods())
            methods += " " + m->name().programmatic;
        lines.push_back(std::move(methods));
        return lines;
    }
    static constexpr std::string_view help =
        "edit-composite NAME | set-composite NAME VALUES | set NAME VALUE | set-generic NAME VALUE "
        "| add-generic NAME VALUE | erase-generic NAME | set-at NAME PATH VALUE | insert-at NAME "
        "PATH INDEX VALUE | erase-at NAME PATH INDEX | edit NAME | follow NAME [INDEX ...] | "
        "select ID | create CLASS ID | duplicate ID | call NAME ARGS | back | undo | redo | list | "
        "quit";
    CommandResult execute(std::string_view line) {
        try {
            std::istringstream cmd{std::string(line)};
            std::string op, n;
            cmd >> op;
            auto read_field_name = [&] {
                cmd >> std::ws;
                if (cmd.peek() == '"')
                    n = serialization::detail::quoted_read(cmd, 4096);
                else if (!(cmd >> n))
                    throw std::invalid_argument("missing property name");
            };
            if (op == "quit")
                return {false, {}};
            if (op == "edit-composite") {
                cmd >> n;
                if (!backend_)
                    throw std::logic_error("no interactive editor backend");
                session_.edit_composite_interactively(n, *backend_);
            } else if (op == "set-composite") {
                cmd >> n;
                session_.edit_composite_text(n, cmd);
            } else if (op == "set") {
                read_field_name();
                std::string value;
                std::getline(cmd >> std::ws, value);
                session_.edit_text(n, value);
            } else if (op == "set-generic" || op == "add-generic" || op == "erase-generic") {
                read_field_name();
                if (op == "erase-generic") {
                    cmd >> std::ws;
                    if (cmd.peek() != EOF)
                        throw std::invalid_argument("trailing erase input");
                    session_.erase_generic(n);
                } else {
                    std::string value;
                    std::getline(cmd >> std::ws, value);
                    if (op == "add-generic")
                        session_.add_generic_text(std::move(n), value);
                    else
                        session_.edit_generic_text(n, value);
                }
            } else if (op == "set-at" || op == "insert-at" || op == "erase-at") {
                std::string path, index, value;
                read_field_name();
                if (!(cmd >> path))
                    throw std::invalid_argument("missing collection path");
                auto indices = path_token(path);
                if (op == "set-at") {
                    std::getline(cmd >> std::ws, value);
                    session_.edit_path_text(n, indices, value);
                } else {
                    if (!(cmd >> index))
                        throw std::invalid_argument("missing collection index");
                    auto i = index_token(index);
                    if (op == "insert-at") {
                        std::getline(cmd >> std::ws, value);
                        session_.insert_path_text(n, indices, i, value);
                    } else {
                        cmd >> std::ws;
                        if (cmd.peek() != EOF)
                            throw std::invalid_argument("trailing erase input");
                        session_.erase_path(n, indices, i);
                    }
                }
            } else if (op == "edit") {
                read_field_name();
                if (!backend_)
                    throw std::logic_error("no interactive editor backend");
                session_.edit_interactively(n, *backend_);
            } else if (op == "follow") {
                cmd >> n;
                std::vector<std::size_t> path;
                for (std::string token; cmd >> token;) {
                    std::size_t index{};
                    auto r = std::from_chars(token.data(), token.data() + token.size(), index);
                    if (r.ec != std::errc{} || r.ptr != token.data() + token.size())
                        throw std::invalid_argument("invalid path index");
                    path.push_back(index);
                }
                session_.follow_path(n, path);
            } else if (op == "select") {
                cmd >> n;
                session_.select(n);
            } else if (op == "create") {
                std::string id;
                cmd >> n >> id;
                session_.create(n, id);
            } else if (op == "duplicate") {
                cmd >> n;
                session_.duplicate(n);
            } else if (op == "call") {
                cmd >> n;
                return {true, session_.invoke_text(n, cmd)};
            } else if (op == "back")
                session_.back();
            else if (op == "undo")
                session_.undo();
            else if (op == "redo")
                session_.redo();
            else if (op == "list" || op.empty()) {
            } else
                return {true, "Unknown command"};
            return {true, {}};
        } catch (const std::exception& e) {
            return {true, std::string("Error: ") + e.what()};
        }
    }
};
class StreamBackend : public Backend {
    std::istream& in_;
    std::ostream& out_;

public:
    StreamBackend(std::istream& in, std::ostream& out) : in_(in), out_(out) {}
    std::optional<std::string> prompt(const CProperty& p, std::string_view current) override {
        return prompt_text(p.name().human, current);
    }
    std::optional<std::string> prompt_inferred(const ReflectedPropertyView& p,
                                               std::string_view current) override {
        return prompt_text(p.name().human, current);
    }
    void present(Session& s) override {
        CommandModel model(s, this);
        for (std::string line;;) {
            for (auto& row : model.rows())
                out_ << row << '\n';
            out_ << CommandModel::help << '\n';
            if (!std::getline(in_, line))
                return;
            auto result = model.execute(line);
            if (!result.keep_open)
                return;
            if (!result.message.empty())
                out_ << result.message << '\n';
        }
    }

private:
    std::optional<std::string> prompt_text(std::string_view name, std::string_view current) {
        out_ << name << " [" << current << "]: ";
        std::string v;
        if (!std::getline(in_, v))
            return std::nullopt;
        return v;
    }
};
} // namespace lo6rs::editor
