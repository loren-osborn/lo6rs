#pragma once
#include <lorrs/reflection.hpp>
#include <cstdint>
namespace lorrs {
template<class Tag> class ListIndex {
    std::int32_t value_=-1;
public:
    constexpr ListIndex()=default;
    explicit constexpr ListIndex(std::int32_t v):value_(v) {}
    constexpr std::int32_t value() const noexcept { return value_; }
    constexpr bool is_null() const noexcept { return value_==-1; }
    constexpr bool operator==(const ListIndex&) const noexcept=default;
};
namespace serialization {
// A bare index codec is for explicitly positional data. A list-item descriptor
// overrides it with stable named identity, including when nested in collections.
template<class Tag,class F> struct Codec<ListIndex<Tag>,F> {
    static void write(std::ostream& s,const ListIndex<Tag>& v,const Context& c) { Codec<std::int32_t,F>::write(s,v.value(),c); }
    static ListIndex<Tag> read(std::istream& s,const Context& c) { return ListIndex<Tag>{Codec<std::int32_t,F>::read(s,c)}; }
};
}
class CListBase;
namespace detail { inline auto& lists() { static std::vector<const CListBase*> v;return v; } }
inline const auto& list_registry() { return detail::lists(); }
class CListBase {
    Name name_;
protected:
    explicit CListBase(Name n):name_(std::move(n)) {
        for(auto p:list_registry()) if(p->name().programmatic==name_.programmatic||p->name().human==name_.human) throw std::invalid_argument("duplicate list name");
        detail::lists().push_back(this);
    }
public:
    CListBase(const CListBase&)=delete; CListBase& operator=(const CListBase&)=delete;
    virtual ~CListBase(){ auto& v=detail::lists(); v.erase(std::remove(v.begin(),v.end(),this),v.end()); }
    const Name& name() const noexcept { return name_; }
    virtual std::size_t size() const noexcept=0;
    virtual std::vector<std::int32_t> ids() const=0;
    virtual bool valid_id(std::int32_t) const noexcept=0;
    virtual const Name& item_name(std::int32_t) const=0;
    virtual const void* item_address(std::int32_t) const=0;
    virtual const CType& element_type() const noexcept=0;
    virtual std::int32_t find_id(std::string_view,bool human=false) const=0;
    virtual bool editable() const noexcept {return false;}
    std::any copy_item(std::int32_t id) const {return element_type().copy_value(item_address(id));}
    virtual std::int32_t insert_value(Name,const std::any&){throw std::logic_error("read-only list");}
    virtual void assign_item(std::int32_t,const std::any&){throw std::logic_error("read-only list");}
    virtual void erase_id(std::int32_t){throw std::logic_error("read-only list");}
};
// Read-only registry adapters. Their IDs are enumeration positions, not
// persistent reference identities; clients must not retain addresses across
// registration or removal of another list.
template<class T,class Source> class RegistryList final : public CListBase {
    TypedType<const T*> element_=value_type<const T*>();
    const auto& entries() const {return Source::entries();}
public:
    explicit RegistryList(Name n):CListBase(std::move(n)){}
    std::size_t size() const noexcept override {return entries().size();}
    bool valid_id(std::int32_t id) const noexcept override {return id>=0&&static_cast<std::size_t>(id)<size();}
    std::vector<std::int32_t> ids() const override {std::vector<std::int32_t> out;if(size()>static_cast<std::size_t>(INT32_MAX))throw std::overflow_error("registry too large");for(std::size_t i=0;i<size();++i)out.push_back(static_cast<std::int32_t>(i));return out;}
    const Name& item_name(std::int32_t id) const override {if(!valid_id(id))throw std::out_of_range("registry index");return entries()[static_cast<std::size_t>(id)]->name();}
    const void* item_address(std::int32_t id) const override {if(!valid_id(id))throw std::out_of_range("registry index");return &entries()[static_cast<std::size_t>(id)];}
    const CType& element_type() const noexcept override {return *element_;}
    std::int32_t find_id(std::string_view n,bool human=false) const override {for(auto id:ids()){auto& name=item_name(id);if((human?name.human:name.programmatic)==n)return id;}throw std::out_of_range("unknown registry name");}
};
namespace detail {
struct ClassSource {static const auto& entries(){return class_registry();}};
struct ListSource {static const auto& entries(){return list_registry();}};
}
inline const CListBase& class_list(){static RegistryList<CClassInfo,detail::ClassSource> list({"lorrs.classes","Classes"});return list;}
inline const CListBase& list_list(){static RegistryList<CListBase,detail::ListSource> list({"lorrs.lists","Lists"});return list;}
namespace detail {inline const auto* const class_list_registration=&class_list();inline const auto* const list_list_registration=&list_list();}
template<class T,class Tag=T> class CList final : public CListBase {
    struct Entry { Name name; T value; };
    std::vector<std::unique_ptr<Entry>> entries_;
    std::size_t count_{}; TypedType<T> element_; bool generic_edits_;
    const Entry& entry(std::int32_t i) const { if(!valid_id(i)) throw std::out_of_range("invalid list index"); return *entries_[static_cast<std::size_t>(i)]; }
public:
    using index_type=ListIndex<Tag>;
    explicit CList(Name n,TypedType<T> element=value_type<T>(),bool generic_edits=true):CListBase(std::move(n)),element_(std::move(element)),generic_edits_(generic_edits) { if(!element_) throw std::invalid_argument("null list element descriptor"); }
    std::size_t size() const noexcept override { return count_; }
    std::vector<std::int32_t> ids() const override { std::vector<std::int32_t> r; for(std::size_t i=0;i<entries_.size();++i) if(entries_[i]) r.push_back(static_cast<std::int32_t>(i)); return r; }
    bool valid_id(std::int32_t i) const noexcept override { return i>=0&&static_cast<std::size_t>(i)<entries_.size()&&bool(entries_[static_cast<std::size_t>(i)]); }
    bool valid(index_type i) const noexcept { return valid_id(i.value()); }
    const Name& item_name(std::int32_t i) const override { return entry(i).name; }
    const void* item_address(std::int32_t i) const override { return &entry(i).value; }
    const CType& element_type() const noexcept override { return *element_; }
    const T& at(index_type i) const { return entry(i.value()).value; }
    T& at(index_type i) { return const_cast<T&>(std::as_const(*this).at(i)); }
    std::int32_t find_id(std::string_view n,bool human=false) const override { for(auto id:ids()) { auto& name=item_name(id); if((human?name.human:name.programmatic)==n) return id; } throw std::out_of_range("unknown list item: "+std::string(n)); }
    index_type find(std::string_view n) const { return index_type{find_id(n)}; }
    index_type insert(Name n,T value) {
        for(auto id:ids()) { auto& name=item_name(id); if(name.programmatic==n.programmatic||name.human==n.human) throw std::invalid_argument("duplicate item name"); }
        if(entries_.size()>=static_cast<std::size_t>(INT32_MAX)) throw std::overflow_error("list index exhausted");
        element_->validate(&value); auto i=static_cast<std::int32_t>(entries_.size()); entries_.push_back(std::make_unique<Entry>(Entry{std::move(n),std::move(value)})); ++count_; return index_type{i};
    }
    bool editable() const noexcept override {return generic_edits_&&std::is_copy_constructible_v<T>&&std::is_copy_assignable_v<T>;}
    std::int32_t insert_value(Name n,const std::any& v) override {if(!editable())throw std::logic_error("read-only list");if constexpr(std::is_copy_constructible_v<T>)return insert(std::move(n),std::any_cast<const T&>(v)).value();else throw std::logic_error("noncopyable list value");}
    void assign_item(std::int32_t id,const std::any& v) override {if(!editable())throw std::logic_error("read-only list");element_->assign_value(&at(index_type{id}),v);}
    void erase_id(std::int32_t id) override {if(!editable())throw std::logic_error("read-only list");erase(index_type{id});}
    void erase(index_type i) { if(!valid(i)) throw std::out_of_range("invalid list index"); entries_[static_cast<std::size_t>(i.value())].reset(); --count_; }
};
template<class T,class Tag> class CListItemType final : public NativeType<ListIndex<Tag>> {
    using Index=ListIndex<Tag>; using List=CList<T,Tag>; List& (*accessor_)(); bool nullable_;
public:
    CListItemType(List& (*accessor)(),bool nullable):accessor_(accessor),nullable_(nullable) { if(!accessor_) throw std::invalid_argument("null list accessor"); }
    TypeKind kind() const noexcept override { return TypeKind::list_item; }
    bool nullable() const noexcept override { return nullable_; }
    const CListBase* target_list() const override { return &accessor_(); }
    std::int32_t list_index(const std::any& a) const override { auto v=std::any_cast<Index>(a);validate(&v);return v.value(); }
    std::any list_value(std::int32_t id) const override { Index v{id};validate(&v);return v; }
    bool equals(const CType& rhs) const noexcept override { auto p=dynamic_cast<const CListItemType*>(&rhs); return p&&p->accessor_==accessor_&&p->nullable_==nullable_; }
    void validate(const void* p) const override { auto index=*static_cast<const Index*>(p); if(index.is_null()&&nullable_) return; if(!accessor_().valid(index)) throw std::out_of_range("invalid list reference"); }
    const void* dereference(const void* p) const override { validate(p); auto index=*static_cast<const Index*>(p); return index.is_null()?nullptr:&accessor_().at(index); }
    void write(std::ostream& s,const void* p,const serialization::Format& f,const serialization::Context& c) const override {
        validate(p); auto index=*static_cast<const Index*>(p); std::string name; if(!index.is_null()) { auto& n=accessor_().item_name(index.value()); name=f.human_readable?n.human:n.programmatic; }
        serialization::write_dispatch(static_cast<serialization::ConfiguredFormats*>(nullptr),f,s,name,c);
    }
    void read(std::istream& s,void* p,const serialization::Format& f,const serialization::Context& c) const override {
        auto name=serialization::read_dispatch<std::string>(static_cast<serialization::ConfiguredFormats*>(nullptr),f,s,c); Index index; if(!name.empty()) index=Index{accessor_().find_id(name,f.human_readable)}; validate(&index); *static_cast<Index*>(p)=index;
    }
};
template<class T,class Tag> TypedType<ListIndex<Tag>> list_item_type(CList<T,Tag>& (*accessor)(),bool nullable=true) { return std::make_shared<CListItemType<T,Tag>>(accessor,nullable); }
} // namespace lorrs
