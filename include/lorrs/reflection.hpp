#pragma once
#include <lorrs/formats.hpp>
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <typeindex>
#include <type_traits>
#include <utility>
#include <vector>

namespace lorrs {
struct Name {
    std::string programmatic, human;
    Name(std::string p, std::string h) : programmatic(std::move(p)), human(std::move(h)) {
        if (programmatic.empty() || human.empty()) throw std::invalid_argument("empty reflection name");
    }
};
class CType {
public:
    virtual ~CType() = default;
    virtual std::type_index native_type() const noexcept = 0;
    virtual std::size_t size() const noexcept = 0;
    virtual std::size_t alignment() const noexcept = 0;
    virtual bool equals(const CType&) const noexcept = 0;
    virtual void validate(const void*) const = 0;
    virtual void write(std::ostream&,const void*,const serialization::Format&,const serialization::Context&) const = 0;
    virtual void read(std::istream&,void*,const serialization::Format&,const serialization::Context&) const = 0;
};
using TypePtr = std::shared_ptr<const CType>;
template<class T> class NativeType : public CType {
public:
    using native = T;
    std::type_index native_type() const noexcept override { return typeid(T); }
    std::size_t size() const noexcept override { return sizeof(T); }
    std::size_t alignment() const noexcept override { return alignof(T); }
    bool equals(const CType& rhs) const noexcept override { return typeid(*this)==typeid(rhs); }
    void validate(const void*) const override {}
    void write(std::ostream& s,const void* p,const serialization::Format& f,const serialization::Context& c) const override {
        if constexpr(serialization::FullySerializable<T>) { validate(p); serialization::write_dispatch(static_cast<serialization::ConfiguredFormats*>(nullptr),f,s,*static_cast<const T*>(p),c); }
        else throw serialization::Error("type has no serialization contract");
    }
    void read(std::istream& s,void* p,const serialization::Format& f,const serialization::Context& c) const override {
        if constexpr(serialization::FullySerializable<T> && std::is_move_assignable_v<T>) { auto v=serialization::read_dispatch<T>(static_cast<serialization::ConfiguredFormats*>(nullptr),f,s,c); validate(&v); *static_cast<T*>(p)=std::move(v); }
        else throw serialization::Error("type has no deserialization contract");
    }
};
template<class T> using TypedType = std::shared_ptr<const NativeType<T>>;
template<std::integral T> requires (!std::same_as<T,bool>)
class CIntegerType final : public NativeType<T> {
    T min_, max_;
public:
    CIntegerType(T min, T max) : min_(min), max_(max) { if (max < min) throw std::invalid_argument("inverted bounds"); }
    T minimum() const noexcept { return min_; }
    T maximum() const noexcept { return max_; }
    bool equals(const CType& rhs) const noexcept override {
        auto p = dynamic_cast<const CIntegerType*>(&rhs); return p && p->min_==min_ && p->max_==max_;
    }
    void validate(const void* value) const override {
        const T v=*static_cast<const T*>(value); if(v<min_ || v>max_) throw std::out_of_range("integer outside semantic range");
    }
};
template<std::integral T> requires (!std::same_as<T,bool>)
TypedType<T> integer_type(T min=std::numeric_limits<T>::lowest(), T max=std::numeric_limits<T>::max()) { return std::make_shared<CIntegerType<T>>(min,max); }
inline TypedType<std::string> string_type() { return std::make_shared<NativeType<std::string>>(); }
class CClassInfo;
class CObject {
public:
    virtual ~CObject() = default;
    virtual const CClassInfo& class_info() const = 0;
    static const CClassInfo& static_class_info();
};
using ClassAccessor = const CClassInfo& (*)();
class CProperty {
    Name name_; TypePtr type_;
    std::function<void*(CObject&)> mutable_;
    std::function<const void*(const CObject&)> const_;
public:
    template<class C, class T> requires std::derived_from<C,CObject> && (!std::is_const_v<T>)
    CProperty(Name name, T C::* member, TypedType<T> type) : name_(std::move(name)), type_(std::move(type)),
        mutable_([member](CObject& obj)->void* { return std::addressof(dynamic_cast<C&>(obj).*member); }),
        const_([member](const CObject& obj)->const void* { return std::addressof(dynamic_cast<const C&>(obj).*member); }) {
        if (!type_) throw std::invalid_argument("null type descriptor");
    }
    const Name& name() const noexcept { return name_; }
    const CType& type() const noexcept { return *type_; }
    void* address(CObject& obj) const { return mutable_(obj); }
    const void* address(const CObject& obj) const { return const_(obj); }
    template<class T> const T& get(const CObject& obj) const {
        if(type_->native_type()!=typeid(T)) throw std::invalid_argument("property native type mismatch");
        return *static_cast<const T*>(address(obj));
    }
    template<class T> void set(CObject& obj, const T& value) const {
        if(type_->native_type()!=typeid(T)) throw std::invalid_argument("property native type mismatch");
        type_->validate(&value); *static_cast<T*>(address(obj))=value;
    }
};
struct CSerializedField { std::string property, human; };
struct CCompatibilityProfile { Name name; std::vector<CSerializedField> fields; };
class CClassInfo {
    Name name_; const CClassInfo* parent_; std::vector<CProperty> properties_; std::vector<CCompatibilityProfile> profiles_;
public:
    CClassInfo(Name name, const CClassInfo* parent) : name_(std::move(name)), parent_(parent) {}
    const Name& name() const noexcept { return name_; }
    const CClassInfo* parent() const noexcept { return parent_; }
    bool is_a(const CClassInfo& other) const noexcept { for(auto p=this;p;p=p->parent_) if(p==&other) return true; return false; }
    const std::vector<CProperty>& own_properties() const noexcept { return properties_; }
    std::vector<const CProperty*> properties() const {
        auto v=parent_?parent_->properties():std::vector<const CProperty*>{};
        for(auto& p:properties_) v.push_back(&p);
        return v;
    }
    const CProperty& property(std::string_view name) const {
        for(auto p:properties()) if(p->name().programmatic==name) return *p;
        throw std::out_of_range("unknown property: "+std::string(name));
    }
    const auto& profiles() const noexcept { return profiles_; }
    const CCompatibilityProfile& profile(std::string_view name) const {
        for(auto& p:profiles_) if(p.name.programmatic==name) return p;
        throw std::out_of_range("unknown compatibility profile");
    }
    void add_profile(Name name,std::vector<CSerializedField> fields) {
        for(auto& p:profiles_) if(p.name.programmatic==name.programmatic) throw std::invalid_argument("duplicate profile");
        for(std::size_t i=0;i<fields.size();++i) {
            auto& f=fields[i]; bool found=false;
            for(auto& p:properties_) if(p.name().programmatic==f.property) found=true;
            if(!found||f.human.empty()) throw std::invalid_argument("invalid profile field");
            for(std::size_t j=0;j<i;++j) if(fields[j].human==f.human||fields[j].property==f.property) throw std::invalid_argument("duplicate profile field");
        }
        profiles_.push_back({std::move(name),std::move(fields)});
    }
    template<class C,class T> void add_property(Name n, T C::* member, TypedType<T> type) {
        static_assert(serialization::FullySerializable<T>, "serializable property must implement both directions of every configured format");
        static_assert(std::is_move_assignable_v<T>, "serializable property must be assignable");
        for(auto p:properties()) if(p->name().programmatic==n.programmatic || p->name().human==n.human) throw std::invalid_argument("duplicate property name");
        properties_.emplace_back(std::move(n),member,std::move(type));
    }
};
namespace detail {
inline std::vector<const CClassInfo*>& registry() { static std::vector<const CClassInfo*> value; return value; }
inline void register_class(const CClassInfo& info) {
    for(auto p:registry()) {
        if(p==&info) return;
        if(p->name().programmatic==info.name().programmatic || p->name().human==info.name().human) throw std::invalid_argument("duplicate class name");
    }
    registry().push_back(&info);
}
}
inline const std::vector<const CClassInfo*>& class_registry() { return detail::registry(); }
inline const CClassInfo& CObject::static_class_info() {
    static const auto info=[] { auto p=std::make_unique<CClassInfo>(Name{"lorrs::CObject","Object"},nullptr); detail::register_class(*p); return p; }();
    return *info;
}
} // namespace lorrs

#define LORRS_DETAIL_JOIN2(a,b) a##b
#define LORRS_DETAIL_JOIN(a,b) LORRS_DETAIL_JOIN2(a,b)
#define LORRS_DECLARE_CLASS(CLASS, PARENT) \
public: using lorrs_self = CLASS; using lorrs_parent = PARENT; \
    static const ::lorrs::CClassInfo& static_class_info(); \
    const ::lorrs::CClassInfo& class_info() const override { return static_class_info(); }
#define LORRS_BEGIN_CLASS(CLASS, HUMAN) LORRS_BEGIN_CLASS_NAMED(CLASS, #CLASS, HUMAN)
#define LORRS_BEGIN_CLASS_NAMED(CLASS, PROGRAMMATIC, HUMAN) \
    namespace { [[maybe_unused]] const auto* const LORRS_DETAIL_JOIN(lorrs_registrar_,__LINE__)= &CLASS::static_class_info(); } \
    const ::lorrs::CClassInfo& CLASS::static_class_info() { \
        static const auto info=[] { \
            auto builder=std::make_unique<::lorrs::CClassInfo>(::lorrs::Name{PROGRAMMATIC,HUMAN}, &lorrs_parent::static_class_info());
#define LORRS_PROPERTY(MEMBER,HUMAN,...) builder->add_property(::lorrs::Name{#MEMBER,HUMAN}, &lorrs_self::MEMBER, (__VA_ARGS__))
#define LORRS_PROFILE(PROGRAMMATIC,HUMAN,...) builder->add_profile(::lorrs::Name{PROGRAMMATIC,HUMAN}, __VA_ARGS__)
#define LORRS_END_CLASS() ::lorrs::detail::register_class(*builder); return builder; }(); return *info; }
