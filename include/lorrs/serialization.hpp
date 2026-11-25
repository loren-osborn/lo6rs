#pragma once
#include <lorrs/reflection.hpp>
namespace lorrs::serialization {
inline void Context::select(const CClassInfo& cls,std::string name) { (void)cls.profile(name); profiles[&cls]=std::move(name); }
namespace detail {
struct BoundField { const CProperty* property; const CSerializedField* adapter; std::string_view name; };
inline std::vector<BoundField> fields(const CClassInfo& cls,const Context& c) {
    auto result=cls.parent()?fields(*cls.parent(),c):std::vector<BoundField>{};
    if(auto i=c.profiles.find(&cls);i!=c.profiles.end()) {
        for(auto& f:cls.profile(i->second).fields) {
            if(f.custom_write) result.push_back({nullptr,&f,f.human});
            else result.push_back({&cls.property(f.property),nullptr,f.human});
        }
    } else for(auto& p:cls.own_properties()) result.push_back({&p,nullptr,p.name().human});
    for(std::size_t i=0;i<result.size();++i) for(std::size_t j=0;j<i;++j) if(result[i].name==result[j].name) throw Error("conflicting serialized field names");
    return result;
}
inline void check_format(const Format& f) { for(auto p:formats()) if(p==&f) return; throw Error("format not configured"); }
}
inline void write_object(std::ostream& s,const CObject& o,const Format& f,const Context& c={}) {
    detail::check_format(f); if(!c.max_depth)throw Error("object depth limit exceeded"); auto fields=detail::fields(o.class_info(),c); f.begin_write(s);
    for(auto& field:fields) {
        f.field_write(s,field.name);
        if(field.adapter) field.adapter->custom_write(s,o,f,c);
        else field.property->type().write(s,field.property->address(o),f,c);
        f.field_end_write(s);
    }
    f.end_write(s); if(!s) throw Error("write failed");
}
inline void read_object(std::istream& s,CObject& o,const Format& f,const Context& c={}) {
    detail::check_format(f); if(!c.max_depth)throw Error("object depth limit exceeded"); auto fields=detail::fields(o.class_info(),c);
    std::vector<std::function<void()>> staged; staged.reserve(fields.size());f.begin_read(s);
    for(auto& field:fields) {
        f.field_read(s,field.name);
        if(field.adapter) staged.push_back(field.adapter->custom_stage(s,o,f,c));
        else {auto p=field.property;auto v=p->type().read_value(s,p->address(o),f,c);staged.push_back([p,&o,v=std::move(v)]{p->type().assign_value(p->address(o),v);});}
        f.field_end_read(s);
    }
    f.end_read(s);
    // Parsing is non-mutating. Protect registered members from a failing migration setter.
    std::vector<std::pair<const CProperty*,std::any>> snapshots;
    for(auto p:o.class_info().properties())snapshots.emplace_back(p,p->type().copy_value(p->address(o)));
    try {for(auto& apply:staged)apply();for(auto p:o.class_info().properties())p->type().validate(p->address(o));}
    catch(...) {
        try {for(auto& [p,v]:snapshots)p->type().restore_value(p->address(o),v);}
        catch(...) {throw Error("rollback failed: native assignment threw");}
        throw;
    }
}
// Inline objects always serialize the exact declared class. Indirect object
// references instead use the identity table and permit compatible subclasses.
template<class T,class F> requires std::derived_from<T,CObject> && std::default_initializable<T> && std::copy_constructible<T> && std::is_copy_assignable_v<T>
struct Codec<T,F> {
    static void write(std::ostream& s,const T& v,const Context& c) {if(typeid(v)!=typeid(T))throw Error("inline object type mismatch");if(c.max_depth<2)throw Error("object depth limit exceeded");auto child=c;--child.max_depth;write_object(s,v,format<F>(),child);}
    static T read(std::istream& s,const Context& c) {if(c.max_depth<2)throw Error("object depth limit exceeded");auto child=c;--child.max_depth;T v;read_object(s,v,format<F>(),child);return v;}
};
} // namespace lorrs::serialization
namespace lorrs {
template<class T> requires std::derived_from<T,CObject>
class CObjectType final : public NativeType<T> {
public:
    TypeKind kind() const noexcept override {return TypeKind::object;}
    ClassAccessor class_accessor() const noexcept override {return &T::static_class_info;}
    const CObject* object_reference_from_value(const std::any& a,bool constant) const override {if(constant)return &std::any_cast<std::reference_wrapper<const T>>(a).get();return &std::any_cast<std::reference_wrapper<T>>(a).get();}
    void validate(const void* p) const override {auto& object=*static_cast<const T*>(p);if(typeid(object)!=typeid(T))throw std::invalid_argument("inline object must have exact type");for(auto prop:object.class_info().properties())prop->type().validate(prop->address(object));}
};
template<class T> requires std::derived_from<T,CObject>
TypedType<T> object_type(){return make_type<CObjectType<T>>();}
}
