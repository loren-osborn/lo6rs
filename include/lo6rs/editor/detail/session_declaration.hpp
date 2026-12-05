/** @file
 * @brief Session state and interface; use editor/session.hpp for definitions.
 */
#pragma once
#include <lo6rs/editor/registry.hpp>
#include <lo6rs/editor/detail/history.hpp>
#include <lo6rs/property_view.hpp>
#include <sstream>

namespace lo6rs::editor {
struct CField {
    CName name;
    const CType* type;
    memory::any value;
    PropertyPresentation presentation = PropertyPresentation::NORMAL;
    bool inferred = false;
    TypePtr type_owner{}; // retain provisional descriptors in field snapshots
    bool dynamic = false;
};
/// Backend-independent editing of live native objects. Bindings and views
/// are borrowed unless the object was created or duplicated by this session.
/// Optional retained history owns value snapshots, not object targets. The backend and registry
/// are borrowed and must outlive their use. This is a single-threaded API.
class CSession {
    CObjectView m_selected;
    memory::Vector<CObjectView> m_navigation;
    memory::UnorderedMap<std::string, CObjectView> m_objects;
    memory::Vector<std::shared_ptr<CObject>> m_owned;
    internal::CHistory m_history;
    CBackend* m_pBackend{};
    CEditorRegistry* m_pEditors{};
    const serialization::CFormat* m_pReadable{};
    memory::any m_applicationContext;
    memory::any m_formatState;
    using GenericSnapshot = serialization::GenericSnapshot;
    /// Select a configured human-readable codec; prefer Text by default.
    static const serialization::CFormat* select_readable(const serialization::CFormat* pRequested);
    const serialization::CFormat& readable_format() const;
    /// Rebuild codec context from live identity bindings and caller format state.
    serialization::CContext context() const;
    const CProperty& property(std::string_view n) const;
    CReflectedPropertyView reflected(std::string_view name) const;
    void require_editable(const CProperty& p, bool composite = false) const;
    CEditorRegistry::CComposite composite_named(std::string_view name) const;
    static void require_end(std::istream& in);
    /// Stage a complete native-property snapshot before assignment.
    void commit(const CProperty& p, memory::any next, bool composite = false);
    /// Dispatch a reflected edit to native, dynamic or inferred storage.
    void edit_value(const CReflectedPropertyView& p, memory::any next);
    void commit_generic_structure(GenericSnapshot before, GenericSnapshot after);
    void commit_dynamic_structure(CDynamicPropertyBag before, CDynamicPropertyBag after);
    /// Rebuild a boxed nested value and commit the entire reflected property.
    template <class Edit>
    void modify_path(std::string_view name, std::span<const std::size_t> path, const Edit& edit);
    std::pair<const CType*, const void*> locate_path(std::string_view name,
                                                     std::span<const std::size_t> path) const;
    /// Prepare allocation and identity validation before publishing an owned object.
    CObject& publish_owned(std::string id, std::shared_ptr<CObject> pObject);

public:
    explicit CSession(CBackend* pBackend = nullptr, CEditorRegistry* pEditors = nullptr,
                     const serialization::CFormat* pReadable = nullptr,
                     HistoryRetention retention = HistoryRetention::RETAIN)
        : m_history(retention), m_pBackend(pBackend), m_pEditors(pEditors),
          m_pReadable(select_readable(pReadable)) {}
    /// Edit without retaining successful snapshots, if requested. Failed edits
    /// and transactions retain the same rollback guarantees in either mode.
    explicit CSession(HistoryRetention retention) : CSession(nullptr, nullptr, nullptr, retention) {}
    /// Group reflected edits; roll them back on failure. Untracked native
    /// changes and arbitrary method side effects are outside this contract.
    template <class Edit> void transaction(Edit&& edit) {
        m_history.transaction([&] { std::invoke(std::forward<Edit>(edit), *this); });
    }
    memory::any& application_context() noexcept {
        return m_applicationContext;
    }
    const memory::any& application_context() const noexcept {
        return m_applicationContext;
    }
    // Consumer-supplied shared document codec state, not editor UI context.
    memory::any& format_state() noexcept {
        return m_formatState;
    }
    const memory::any& format_state() const noexcept {
        return m_formatState;
    }
    /// Release all owning history snapshots. Not permitted during an edit.
    void clear_history() {
        m_history.clear_history();
    }
    bool undo() {
        return m_history.undo();
    }
    bool redo() {
        return m_history.redo();
    }

    // Native, dynamic and retained opaque property edits.
    const auto& generic_fields() const;
    /// Replace retained opaque evidence using its originating format, dropping its promotion.
    void edit_generic_text(std::string_view key, std::string_view value);
    /// Encode a typed edit using the originating format and preserve undo evidence.
    void edit_promoted(std::string_view key, const memory::any& value);
    /// Explicitly add an opaque field without inferring its type or object references.
    void add_generic_text(std::string key, std::string_view value);
    void erase_generic(std::string_view key);
    void add_dynamic(std::string_view key, std::string_view tag, const memory::any& value);
    void rename_dynamic(std::string_view key, std::string_view replacement);
    void erase_dynamic(std::string_view key);
    std::string text(std::string_view n) const;
    void edit(std::string_view n, memory::any next);
    /// Decode one complete property value in the selected readable format, then commit.
    void edit_text(std::string_view n, std::string_view value);
    /// Restore an authoritative default; inferred fields have no such default.
    void reset(std::string_view n);
    // Structured values and nested collection paths.
    memory::any bitfield_value(std::string_view n, std::string_view member) const;
    void edit_bitfield(std::string_view n, std::string_view member, const memory::any& next);
    void edit_bitfield_text(std::string_view n, std::string_view member, std::string_view text);
    void set_map_entry(std::string_view n, const memory::any& key, const memory::any& value);
    void erase_map_entry(std::string_view n, const memory::any& key);
    void rename_map_key(std::string_view n, const memory::any& old_key, const memory::any& new_key);
    void edit_path(std::string_view n, std::span<const std::size_t> path, const memory::any& next);
    void edit_path(std::string_view n, std::initializer_list<std::size_t> path,
                   const memory::any& next);
    void edit_element(std::string_view n, std::size_t index, const memory::any& next);
    void insert_path(std::string_view n, std::span<const std::size_t> path, std::size_t index,
                     const memory::any& next);
    void insert_path(std::string_view n, std::initializer_list<std::size_t> path, std::size_t index,
                     const memory::any& next);
    void erase_path(std::string_view n, std::span<const std::size_t> path, std::size_t index);
    void erase_path(std::string_view n, std::initializer_list<std::size_t> path, std::size_t index);
    void insert_element(std::string_view n, std::size_t index, const memory::any& next);
    void erase_element(std::string_view n, std::size_t index);
    void insert_default(std::string_view n, std::size_t index);
    void edit_path_text(std::string_view n, std::span<const std::size_t> path,
                        std::string_view text);
    void insert_path_text(std::string_view n, std::span<const std::size_t> path, std::size_t index,
                          std::string_view text);
    // Field presentation, specialized editors and composite controls.
    bool try_specialized_editor(std::string_view name, CBackend& backend);
    bool edit_interactively(std::string_view name, CBackend& backend);
    bool edit_interactively(std::string_view name);
    void present();
    void present(CBackend& backend);
    /// Copy visible fields; snapshots retain provisional type descriptors.
    std::vector<CField> fields() const;
    bool editable(std::string_view name) const;
    std::vector<CEditorRegistry::CComposite> composites() const;
    std::vector<std::string> composite_text(std::string_view name) const;
    /// Validate all values, then apply them as one transaction with optional post-validation.
    void edit_composite(std::string_view name, const std::vector<memory::any>& values,
                        const std::function<void()>& validate = {});
    /// Decode all composite components before applying any edits.
    void edit_composite_text(std::string_view name, std::istream& input,
                             const std::function<void()>& validate = {});
    /// Use the registered control or prompt each component; canceled values are not committed.
    bool edit_composite_interactively(std::string_view name, CBackend& backend);
    // Object bindings, ownership and navigation.
    /// Bind a live view to a unique identity; an expired binding may be reused.
    void bind_view(std::string id, CObjectView view);
    void bind(std::string id, CObject& o);
    void bind(std::string id, const CObject& o);
    std::vector<std::string> object_names() const;
    /// Construct a registered class, bind it, and select it as a session-owned object.
    CObject& create(std::string_view class_name, std::string id);
    /// Copy reflected, dynamic and preserved generic state; do not clone reference targets.
    CObject& duplicate(std::string id);
    std::vector<std::pair<std::int32_t, CName>> list_choices(std::string_view n) const;
    void choose_list_item(std::string_view n, std::int32_t id);
    std::vector<std::string> object_choices(std::string_view n) const;
    void choose_object(std::string_view n, std::optional<std::string_view> id);
    /// Select a live view and retain the previous live selection in navigation history.
    void select_view(CObjectView view);
    void select(CObject& o);
    void select(const CObject& o);
    void select(std::string_view id);
    CObject& selected() const;
    const CObject& inspect() const;
    bool readOnly() const noexcept;
    /// Return to the most recent still-live selection, if any.
    bool back();
    /// Follow a live native object reference, preserving all read-only restrictions.
    void follow_path(std::string_view n, std::span<const std::size_t> path);
    void follow_path(std::string_view n, std::initializer_list<std::size_t> path);
    void follow(std::string_view n);
    /// Invoke a reflected method outside grouped edits; arbitrary side effects are not recorded.
    memory::any invoke(std::string_view n, const std::vector<memory::any>& args);
    /// Decode method arguments and encode the result in the readable format.
    std::string invoke_text(std::string_view n, std::istream& input);
};
} // namespace lo6rs::editor
