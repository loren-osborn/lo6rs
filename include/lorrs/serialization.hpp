#pragma once
#include <lorrs/reflection.hpp>
#include <unordered_set>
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
    detail::check_format(f); if(!c.max_depth)throw Error("object depth limit exceeded"); auto fields=detail::fields(o.class_info(),c);
    const auto* generic=o.generic_data();
    if(generic&&(!generic->properties.empty()||generic->unknown_class_name)){
        if(!f.write_generic||generic->format!=f.id)throw Error("opaque properties require their original named-field format");
        std::unordered_set<std::string_view> keys;
        for(auto& p:generic->properties){if(p.key.empty())throw Error("empty generic property name");if(!keys.insert(p.key).second)throw Error("duplicate generic property: "+p.key);for(auto& field:fields)if(field.name==p.key)throw Error("generic property collides with declared schema");for(auto declared:o.class_info().properties())if(declared->name().programmatic==p.key||declared->name().human==p.key)throw Error("generic property collides with declared property");}
    }
    if(generic&&generic->unknown_class_name){std::vector<std::string> expected;for(auto& field:fields)expected.emplace_back(field.name);if(generic->schema!=expected)throw Error("unknown object cannot change its original schema");}
    // Validate the exact number of emitted fields before touching the stream.
    // Unknown placeholders intentionally omit declared fields absent from the
    // original document; ordinary objects always emit their selected schema.
    std::size_t field_count=0;
    auto count_field=[&](std::string_view name){if(field_count>=c.max_collection)throw Error("object field limit exceeded");++field_count;if(f.next_field&&name.size()>c.max_string)throw Error("field name limit exceeded");};
    for(auto& field:fields)if(!generic||!generic->unknown_class_name||std::find(generic->order.begin(),generic->order.end(),field.name)!=generic->order.end())count_field(field.name);
    if(generic)for(auto& p:generic->properties)count_field(p.key);
    auto write_field=[&](const detail::BoundField& field){f.field_write(s,field.name);if(field.adapter)field.adapter->custom_write(s,o,f,c);else field.property->type().write(s,field.property->address(o),f,c);f.field_end_write(s);};
    auto write_generic=[&](const GenericProperty& p){if(f.write_preserved_header&&!p.header_spelling.empty())f.write_preserved_header(s,p.key,p.header_spelling,c);else f.field_write(s,p.key);f.write_generic(s,p.value,c);f.field_end_write(s);};
    f.begin_write(s);
    std::vector<bool> emitted(fields.size());std::vector<bool> opaque_emitted(generic?generic->properties.size():0);
    std::vector<std::string> schema;for(auto& field:fields)schema.emplace_back(field.name);
    if(generic&&generic->format==f.id&&generic->schema==schema){for(auto& name:generic->order){for(std::size_t i=0;i<fields.size();++i)if(!emitted[i]&&fields[i].name==name){write_field(fields[i]);emitted[i]=true;}for(std::size_t i=0;i<generic->properties.size();++i)if(!opaque_emitted[i]&&generic->properties[i].key==name){write_generic(generic->properties[i]);opaque_emitted[i]=true;}}}
    for(std::size_t i=0;i<fields.size();++i)if(!emitted[i]&&!(generic&&generic->unknown_class_name))write_field(fields[i]);
    if(generic)for(std::size_t i=0;i<generic->properties.size();++i)if(!opaque_emitted[i])write_generic(generic->properties[i]);
    f.end_write(s);if(!s)throw Error("write failed");
}
inline void read_object(std::istream& s,CObject& o,const Format& f,const Context& c={}) {
    detail::check_format(f);if(!c.max_depth)throw Error("object depth limit exceeded");auto fields=detail::fields(o.class_info(),c);
    std::vector<std::function<void()>> staged;staged.reserve(fields.size());
    auto stage=[&](const detail::BoundField& field){if(field.adapter)staged.push_back(field.adapter->custom_stage(s,o,f,c));else {auto p=field.property;auto v=p->type().read_value(s,p->address(o),f,c);staged.push_back([p,&o,v=std::move(v)]{p->assign(o,v);});}};
    auto unknown_class=o.generic_data()?o.generic_data()->unknown_class_name:std::optional<std::string>{};
    auto unknown_base=o.generic_data()?o.generic_data()->unknown_base:nullptr;
    if(!f.next_field&&fields.size()>c.max_collection)throw Error("object field limit exceeded");
    auto field_policy=unknown_class?UnknownFieldPolicy::preserve:c.unknown_fields;
    if(unknown_class&&!f.next_field)throw Error("unknown object requires a named-field format");
    std::unique_ptr<GenericData> generic;
    std::vector<GenericProperty> unknown;
    f.begin_read(s);
    if(f.next_field){
        std::vector<bool> seen(fields.size());std::vector<std::string> order;std::unordered_map<std::string,bool> keys;
        auto next_header=[&]()->std::optional<FieldHeader>{if(f.next_field_header)return f.next_field_header(s,c);auto key=f.next_field(s,c);if(!key)return std::nullopt;return FieldHeader{std::move(*key),{}};};
        while(auto header=next_header()){
            auto* key=&header->key;
            if(order.size()>=c.max_collection)throw Error("object field limit exceeded");
            if(!keys.emplace(*key,true).second)throw Error("duplicate serialized field: "+*key);
            order.push_back(*key);
            auto i=std::find_if(fields.begin(),fields.end(),[&](auto& field){return field.name==*key;});
            if(i!=fields.end()){seen[static_cast<std::size_t>(i-fields.begin())]=true;stage(*i);}
            else {if(field_policy==UnknownFieldPolicy::reject)throw Error("unknown serialized field: "+*key);auto value=f.read_generic(s,c);if(field_policy!=UnknownFieldPolicy::ignore)unknown.push_back({*key,std::move(value),std::move(header->spelling)});}
            f.field_end_read(s);
        }
        for(std::size_t i=0;i<fields.size();++i)if(!seen[i]&&!unknown_class)throw Error("missing serialized field: "+std::string(fields[i].name));
        if(!unknown.empty()||unknown_class){generic=std::make_unique<GenericData>();generic->format=f.id;generic->unknown_class_name=unknown_class;generic->unknown_base=unknown_base;generic->order=std::move(order);for(auto& field:fields)generic->schema.emplace_back(field.name);}
    }else for(auto& field:fields){f.field_read(s,field.name);stage(field);f.field_end_read(s);}
    f.end_read(s);
    // Parse first, then commit. Generic values are installed only after the
    // native fields and delegated callbacks have succeeded.
    std::vector<std::pair<const CProperty*,std::any>> snapshots;for(auto p:o.class_info().properties())snapshots.emplace_back(p,p->type().copy_value(p->address(o)));
    auto previous=o.generic_data()?std::make_unique<GenericData>(*o.generic_data()):nullptr;
    try {
        for(auto& apply:staged)apply();
        for(auto& p:unknown){auto policy=field_policy;if(policy==UnknownFieldPolicy::delegate){if(o.handle_unknown_property(p.key,p.value))continue;policy=c.unknown_fallback;}if(policy==UnknownFieldPolicy::preserve){for(auto declared:o.class_info().properties())if(declared->name().programmatic==p.key||declared->name().human==p.key)throw Error("generic property collides with declared property");generic->properties.push_back(std::move(p));}else if(policy!=UnknownFieldPolicy::ignore)throw Error("unhandled unknown property: "+p.key);}
        for(auto p:o.class_info().properties())p->type().validate(p->address(o));
        if(generic&&generic->properties.empty()&&!generic->unknown_class_name)generic.reset();
        o.replace_generic_data(std::move(generic));
    }catch(...){try{for(auto& [p,v]:snapshots)p->restore(o,v);o.replace_generic_data(std::move(previous));}catch(...){throw Error("rollback failed: native assignment threw");}throw;}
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
    void visit_resource_references(const void* p,const ResourceReferenceVisitor& visit)const override{visit_owned_resource_references(*static_cast<const T*>(p),visit);}
    TypeKind kind() const noexcept override {return TypeKind::object;}
    const CObject* object_target(const void* p)const override{return static_cast<const T*>(p);}
    bool can_follow_unbound_object()const noexcept override{return true;}
    ClassAccessor class_accessor() const noexcept override {return &T::static_class_info;}
    const CObject* object_reference_from_value(const std::any& a,bool constant) const override {if(constant)return &std::any_cast<std::reference_wrapper<const T>>(a).get();return &std::any_cast<std::reference_wrapper<T>>(a).get();}
    void validate(const void* p) const override {auto& object=*static_cast<const T*>(p);if(typeid(object)!=typeid(T))throw std::invalid_argument("inline object must have exact type");for(auto prop:object.class_info().properties())prop->type().validate(prop->address(object));}
};
template<class T> requires std::derived_from<T,CObject>
TypedType<T> object_type(){return make_type<CObjectType<T>>();}
}
