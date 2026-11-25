#pragma once
#include <lorrs/reflection.hpp>
namespace lorrs::serialization {
inline void Context::select(const CClassInfo& cls,std::string name) { (void)cls.profile(name); profiles[&cls]=std::move(name); }
namespace detail {
struct BoundField { const CProperty* property; std::string_view name; };
inline std::vector<BoundField> fields(const CClassInfo& cls,const Context& c) {
    auto result=cls.parent()?fields(*cls.parent(),c):std::vector<BoundField>{};
    if(auto i=c.profiles.find(&cls);i!=c.profiles.end()) {
        for(auto& f:cls.profile(i->second).fields) result.push_back({&cls.property(f.property),f.human});
    } else for(auto& p:cls.own_properties()) result.push_back({&p,p.name().human});
    for(std::size_t i=0;i<result.size();++i) for(std::size_t j=0;j<i;++j) if(result[i].name==result[j].name) throw Error("conflicting serialized field names");
    return result;
}
inline void check_format(const Format& f) { for(auto p:formats()) if(p==&f) return; throw Error("format not configured"); }
}
inline void write_object(std::ostream& s,const CObject& o,const Format& f,const Context& c={}) {
    detail::check_format(f); auto fields=detail::fields(o.class_info(),c); f.begin_write(s);
    for(auto& field:fields) { f.field_write(s,field.name); field.property->type().write(s,field.property->address(o),f,c); f.field_end_write(s); }
    f.end_write(s); if(!s) throw Error("write failed");
}
inline void read_object(std::istream& s,CObject& o,const Format& f,const Context& c={}) {
    detail::check_format(f); auto fields=detail::fields(o.class_info(),c); f.begin_read(s);
    for(auto& field:fields) { f.field_read(s,field.name); field.property->type().read(s,field.property->address(o),f,c); f.field_end_read(s); }
    f.end_read(s);
}
}
