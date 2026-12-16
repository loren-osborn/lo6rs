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
    CName m_name;
    const CType* m_pType;
    memory::any m_value;
    PropertyPresentation m_presentation = PropertyPresentation::NORMAL;
    bool m_bInferred = false;
    TypePtr m_pTypeOwner{}; // retain provisional descriptors in field snapshots
    bool m_bDynamic = false;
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
    serialization::CContext m_compatibilityContext;
    using GenericSnapshot = serialization::GenericSnapshot;
    /// Select a configured human-readable codec; prefer Text by default.
    static const serialization::CFormat*
    selectReadable(const serialization::CFormat* requested_ptr);
    const serialization::CFormat& readableFormat() const;
    /// Rebuild codec context from live identity bindings and caller format state.
    serialization::CContext context() const;
    bool hasSelectedProfile() const;
    void requireNativeExtensionEditing() const;
    const CProperty& property(std::string_view n) const;
    CReflectedPropertyView reflected(std::string_view name) const;
    void requireEditable(const CProperty& p, bool composite_bool = false) const;
    CEditorRegistry::CComposite compositeNamed(std::string_view name) const;
    static void requireEnd(std::istream& in);
    CResult<std::string> renderTextImpl(const CType& type, const void* address_ptr,
                                        CCallStackDebugContext& ctx) const;
    /// Stage a complete native-property snapshot before assignment.
    void commit(const CProperty& p, memory::any next, bool composite_bool = false);
    /// Dispatch a reflected edit to native, dynamic or inferred storage.
    void editValue(const CReflectedPropertyView& p, memory::any next);
    void commitGenericStructure(GenericSnapshot before, GenericSnapshot after);
    void commitDynamicStructure(CDynamicPropertyBag before, CDynamicPropertyBag after);
    /// Rebuild a boxed nested value and commit the entire reflected property.
    template <class Edit>
    void modifyPath(std::string_view name, std::span<const std::size_t> path, const Edit& edit);
    std::pair<const CType*, const void*> locatePath(std::string_view name,
                                                    std::span<const std::size_t> path) const;
    /// Prepare allocation and identity validation before publishing an owned object.
    CObject& publishOwned(std::string id, std::shared_ptr<CObject> object_ptr);

public:
    explicit CSession(CBackend* backend_ptr = nullptr, CEditorRegistry* editors_ptr = nullptr,
                      const serialization::CFormat* readable_ptr = nullptr,
                      HistoryRetention retention = HistoryRetention::RETAIN)
        : m_history(retention), m_pBackend(backend_ptr), m_pEditors(editors_ptr),
          m_pReadable(selectReadable(readable_ptr)) {}
    /// Select an immutable contextual class-definition view for this session.
    /// Only the compatibility selections and owned asset environment are copied;
    /// editor identity bindings and readable codec state remain session-local.
    explicit CSession(const serialization::CContext& compatibility, CBackend* backend_ptr = nullptr,
                      CEditorRegistry* editors_ptr = nullptr,
                      const serialization::CFormat* readable_ptr = nullptr,
                      HistoryRetention retention = HistoryRetention::RETAIN)
        : CSession(backend_ptr, editors_ptr, readable_ptr, retention) {
        m_compatibilityContext.knowledge().m_profiles = compatibility.knowledge().m_profiles;
        if (compatibility.knowledge().m_pAssetContext)
            m_compatibilityContext.knowledge().m_pAssetContext =
                compatibility.knowledge().m_pAssetContext->freeze();
    }
    /// Effective class name for contextual presentation, not native type identity.
    CName className() const;
    /// Edit without retaining successful snapshots, if requested. Failed edits
    /// and transactions retain the same rollback guarantees in either mode.
    explicit CSession(HistoryRetention retention)
        : CSession(nullptr, nullptr, nullptr, retention) {}
    /// Group reflected edits; roll them back on failure. Untracked native
    /// changes and arbitrary method side effects are outside this contract.
    template <class Edit> void transaction(Edit&& edit) {
        m_history.transaction([&] { std::invoke(std::forward<Edit>(edit), *this); });
    }
    memory::any& applicationContext() noexcept {
        return m_applicationContext;
    }
    const memory::any& applicationContext() const noexcept {
        return m_applicationContext;
    }
    // Consumer-supplied shared document codec state, not editor UI context.
    memory::any& formatState() noexcept {
        return m_formatState;
    }
    const memory::any& formatState() const noexcept {
        return m_formatState;
    }
    /// Release all owning history snapshots. Not permitted during an edit.
    void clearHistory() {
        m_history.clearHistory();
    }
    bool undo() {
        return m_history.undo();
    }
    bool redo() {
        return m_history.redo();
    }

    // Native, dynamic and retained opaque property edits.
    const auto& genericFields() const;
    /// Replace retained opaque evidence using its originating format, dropping its promotion.
    void editGenericText(std::string_view key, std::string_view value);
    /// Encode a typed edit using the originating format and preserve undo evidence.
    void editPromoted(std::string_view key, const memory::any& value);
    /// Explicitly add an opaque field without inferring its type or object references.
    void addGenericText(std::string key, std::string_view value);
    void eraseGeneric(std::string_view key);
    void addDynamic(std::string_view key, std::string_view tag, const memory::any& value);
    void renameDynamic(std::string_view key, std::string_view replacement);
    void eraseDynamic(std::string_view key);
    std::string text(std::string_view n) const;
    // Result rendering for terminal presentation. Lookup and custom legacy
    // codecs remain transitional; native codec failures are not thrown.
    CResult<std::string> textImpl(std::string_view n, CCallStackDebugContext& ctx) const;
    void edit(std::string_view n, memory::any next);
    /// Decode one complete property value in the selected readable format, then commit.
    void editText(std::string_view n, std::string_view value);
    /// Restore an authoritative default; inferred fields have no such default.
    void reset(std::string_view n);
    // Structured values and nested collection paths.
    memory::any bitfieldValue(std::string_view n, std::string_view member) const;
    void editBitfield(std::string_view n, std::string_view member, const memory::any& next);
    void editBitfieldText(std::string_view n, std::string_view member, std::string_view text);
    void setMapEntry(std::string_view n, const memory::any& key, const memory::any& value);
    void eraseMapEntry(std::string_view n, const memory::any& key);
    void renameMapKey(std::string_view n, const memory::any& old_key, const memory::any& new_key);
    void editPath(std::string_view n, std::span<const std::size_t> path, const memory::any& next);
    void editPath(std::string_view n, std::initializer_list<std::size_t> path,
                  const memory::any& next);
    void editElement(std::string_view n, std::size_t index, const memory::any& next);
    void insertPath(std::string_view n, std::span<const std::size_t> path, std::size_t index,
                    const memory::any& next);
    void insertPath(std::string_view n, std::initializer_list<std::size_t> path, std::size_t index,
                    const memory::any& next);
    void erasePath(std::string_view n, std::span<const std::size_t> path, std::size_t index);
    void erasePath(std::string_view n, std::initializer_list<std::size_t> path, std::size_t index);
    void insertElement(std::string_view n, std::size_t index, const memory::any& next);
    void eraseElement(std::string_view n, std::size_t index);
    void insertDefault(std::string_view n, std::size_t index);
    void editPathText(std::string_view n, std::span<const std::size_t> path, std::string_view text);
    void insertPathText(std::string_view n, std::span<const std::size_t> path, std::size_t index,
                        std::string_view text);
    // Field presentation, specialized editors and composite controls.
    bool trySpecializedEditor(std::string_view name, CBackend& backend);
    bool editInteractively(std::string_view name, CBackend& backend);
    bool editInteractively(std::string_view name);
    void present();
    void present(CBackend& backend);
    /// Copy visible fields; snapshots retain provisional type descriptors.
    std::vector<CField> fields() const;
    bool editable(std::string_view name) const;
    std::vector<CEditorRegistry::CComposite> composites() const;
    std::vector<std::string> compositeText(std::string_view name) const;
    CResult<std::vector<std::string>> compositeTextImpl(std::string_view name,
                                                        CCallStackDebugContext& ctx) const;
    /// Validate all values, then apply them as one transaction with optional post-validation.
    void editComposite(std::string_view name, const std::vector<memory::any>& values,
                       const std::function<void()>& validate = {});
    /// Decode all composite components before applying any edits.
    void editCompositeText(std::string_view name, std::istream& input,
                           const std::function<void()>& validate = {});
    /// Use the registered control or prompt each component; canceled values are not committed.
    bool editCompositeInteractively(std::string_view name, CBackend& backend);
    // Object bindings, ownership and navigation.
    /// Bind a live view to a unique identity; an expired binding may be reused.
    void bindView(std::string id, CObjectView view);
    void bind(std::string id, CObject& o);
    void bind(std::string id, const CObject& o);
    std::vector<std::string> objectNames() const;
    /// Construct a registered class, bind it, and select it as a session-owned object.
    CObject& create(std::string_view class_name, std::string id);
    /// Copy reflected, dynamic and preserved generic state; do not clone reference targets.
    CObject& duplicate(std::string id);
    std::vector<std::pair<std::int32_t, CName>> listChoices(std::string_view n) const;
    void chooseListItem(std::string_view n, std::int32_t id);
    std::vector<std::string> objectChoices(std::string_view n) const;
    void chooseObject(std::string_view n, std::optional<std::string_view> id);
    /// Select a live view and retain the previous live selection in navigation history.
    void selectView(CObjectView view);
    void select(CObject& o);
    void select(const CObject& o);
    void select(std::string_view id);
    CObject& selected() const;
    const CObject& inspect() const;
    bool readOnly() const noexcept;
    /// Return to the most recent still-live selection, if any.
    bool back();
    /// Follow a live native object reference, preserving all read-only restrictions.
    void followPath(std::string_view n, std::span<const std::size_t> path);
    void followPath(std::string_view n, std::initializer_list<std::size_t> path);
    void follow(std::string_view n);
    /// Invoke a reflected method outside grouped edits; arbitrary side effects are not recorded.
    memory::any invoke(std::string_view n, const std::vector<memory::any>& args);
    /// Decode method arguments and encode the result in the readable format.
    std::string invokeText(std::string_view n, std::istream& input);
};
} // namespace lo6rs::editor
