#pragma once
#include <lo6rs/lists.hpp>
#include <variant>
namespace lo6rs::scripting {
struct ObjectToken { std::size_t id{}; bool operator==(const ObjectToken&) const=default; };
struct ListToken { const CListBase* list{}; std::int32_t index=-1; bool operator==(const ListToken&) const=default; };
struct Value;
using Array=std::vector<Value>;
struct Value : std::variant<std::monostate,bool,double,std::string,ObjectToken,ListToken,Array> {
    using variant::variant;
    using variant::operator=;
};
struct Description { std::vector<Name> properties,methods; };
class Session {
    mutable memory::Vector<ObjectView> objects_;
    const ObjectView& view(ObjectToken t) const {if(t.id>=objects_.size())throw std::out_of_range("invalid script object token");return objects_[t.id];}
    const CObject& object(ObjectToken t) const {return view(t).read();}
    ObjectToken find(const CObject* o,bool read_only=false) const {
        bool exposed=false;
        for(std::size_t i=0;i<objects_.size();++i)if(objects_[i].alive()&&objects_[i].identity()==o){exposed=true;if(objects_[i].read_only()==read_only)return {i};}
        if(exposed&&read_only){objects_.emplace_back(*o);return {objects_.size()-1};}
        throw std::invalid_argument("object is not exposed with requested access");
    }
    template<class T> static std::optional<std::any> number_in(const CType& type,const Value& value) {
        if(type.native_type()!=typeid(T))return std::nullopt;
        auto p=std::get_if<double>(&value);if(!p||!std::isfinite(*p))throw std::invalid_argument("expected finite JavaScript number");
        if constexpr(std::integral<T>) {
            constexpr double safe=9007199254740991.0;
            if(std::trunc(*p)!=*p||std::abs(*p)>safe||static_cast<long double>(*p)<static_cast<long double>(std::numeric_limits<T>::lowest())||static_cast<long double>(*p)>static_cast<long double>(std::numeric_limits<T>::max()))throw std::out_of_range("integer not representable");
        } else if(std::abs(*p)>std::numeric_limits<T>::max())throw std::out_of_range("floating value not representable");
        T result=static_cast<T>(*p); type.validate(&result);return std::any(result);
    }
    template<class T> static std::optional<Value> number_out(const CType& type,const std::any& a) {
        if(type.native_type()!=typeid(T))return std::nullopt;
        auto v=std::any_cast<T>(a);auto d=static_cast<double>(v);
        if(!std::isfinite(d)||(std::integral<T>&&std::abs(d)>9007199254740991.0))throw std::out_of_range("value not representable as a JavaScript number");
        return Value(d);
    }
    std::any native(const CType& t,const Value& value) const {
        if(t.kind()==TypeKind::array||t.kind()==TypeKind::sequence){auto a=std::get_if<Array>(&value);if(!a)throw std::invalid_argument("expected array");std::vector<std::any> items;for(auto& v:*a)items.push_back(native(*t.element_type(),v));return t.compose(items);}
        if(t.kind()==TypeKind::optional){if(std::holds_alternative<std::monostate>(value))return t.compose({});return t.compose({native(*t.element_type(),value)});}
        if(t.kind()==TypeKind::enumeration){auto p=std::get_if<std::string>(&value);if(!p)throw std::invalid_argument("expected enumeration name");return t.enum_value(*p);}
        if(t.kind()==TypeKind::pointer){if(!t.class_accessor())throw std::invalid_argument("native pointer is not scriptable");if(std::holds_alternative<std::monostate>(value))return t.object_value(nullptr);auto p=std::get_if<ObjectToken>(&value);if(!p)throw std::invalid_argument("expected object token");return t.object_value(&object(*p),view(*p).read_only());}
        if(t.kind()==TypeKind::list_item){if(std::holds_alternative<std::monostate>(value))return t.list_value(-1);auto p=std::get_if<ListToken>(&value);if(!p||p->list!=t.target_list())throw std::invalid_argument("incompatible list reference");return t.list_value(p->index);}
        if(t.native_type()==typeid(bool)){auto p=std::get_if<bool>(&value);if(!p)throw std::invalid_argument("expected boolean");return *p;}
        if(t.native_type()==typeid(std::string)||t.native_type()==typeid(memory::String)||t.native_type()==typeid(std::pmr::string)){
            auto p=std::get_if<std::string>(&value);if(!p)throw std::invalid_argument("expected string");
            if(t.native_type()==typeid(memory::String))return memory::String(*p);
            if(t.native_type()==typeid(std::pmr::string))return std::pmr::string(*p,memory::resource());
            return *p;
        }
        // Use native fundamental types, not typedef aliases, so all widths on supported toolchains work.
        auto convert=[&]<class... T>(std::tuple<T...>*){std::optional<std::any> result;((result?void():void(result=number_in<T>(t,value))),...);return result;};
        using Numbers=std::tuple<signed char,unsigned char,char,short,unsigned short,int,unsigned int,long,unsigned long,long long,unsigned long long,float,double>;
        auto v=convert(static_cast<Numbers*>(nullptr));if(v)return std::move(*v);throw std::invalid_argument("type has no JavaScript conversion");
    }
    Value script(const CType& t,const std::any& a) const {
        if(t.kind()==TypeKind::void_type)return std::monostate{};
        if(t.kind()==TypeKind::array||t.kind()==TypeKind::sequence){Array result;for(auto& v:t.elements(a))result.push_back(script(*t.element_type(),v));return result;}
        if(t.kind()==TypeKind::optional){auto items=t.elements(a);return items.empty()?Value(std::monostate{}):script(*t.element_type(),items.front());}
        if(t.kind()==TypeKind::enumeration)return t.enum_name(a);
        if(t.kind()==TypeKind::pointer){if(!t.class_accessor())throw std::invalid_argument("native pointer is not scriptable");auto o=t.object_from_value(a);return o?Value(find(o,t.pointee_const())):Value(std::monostate{});}
        if(t.kind()==TypeKind::list_item){auto id=t.list_index(a);return id<0?Value(std::monostate{}):Value(ListToken{t.target_list(),id});}
        if(t.native_type()==typeid(bool))return std::any_cast<bool>(a);
        if(t.native_type()==typeid(std::string))return std::any_cast<std::string>(a);
        if(t.native_type()==typeid(memory::String))return std::string(std::any_cast<const memory::String&>(a));
        if(t.native_type()==typeid(std::pmr::string))return std::string(std::any_cast<const std::pmr::string&>(a));
        auto convert=[&]<class... T>(std::tuple<T...>*){std::optional<Value> result;((result?void():void(result=number_out<T>(t,a))),...);return result;};
        using Numbers=std::tuple<signed char,unsigned char,char,short,unsigned short,int,unsigned int,long,unsigned long,long long,unsigned long long,float,double>;
        auto v=convert(static_cast<Numbers*>(nullptr));if(v)return std::move(*v);throw std::invalid_argument("type has no JavaScript conversion");
    }
public:
    ObjectToken bind(CObject& o){for(std::size_t i=0;i<objects_.size();++i)if(objects_[i].alive()&&objects_[i].identity()==&o&&!objects_[i].read_only())return {i};objects_.emplace_back(o);return {objects_.size()-1};}
    Description describe(ObjectToken t) const {Description d;auto& cls=object(t).class_info();for(auto p:cls.properties())d.properties.push_back(p->name());for(auto m:cls.methods())d.methods.push_back(m->name());return d;}
    Value get(ObjectToken t,std::string_view n) const {auto& o=object(t);auto& p=o.class_info().property(n);return script(p.type(),p.type().copy_value(p.address(o)));}
    void set(ObjectToken t,std::string_view n,const Value& v) const {auto& o=view(t).get();auto& p=o.class_info().property(n);auto a=native(p.type(),v);p.assign(o,a);}
    Value invoke(ObjectToken t,std::string_view n,const std::vector<Value>& args) const {
        auto& o=object(t);auto& m=o.class_info().method(n);if(args.size()!=m.parameters().size())throw std::invalid_argument("wrong script argument count");std::vector<std::any> a;
        for(std::size_t i=0;i<args.size();++i){auto& p=m.parameters()[i];
            if(p.passing!=Passing::value&&p.type->kind()==TypeKind::object){auto token=std::get_if<ObjectToken>(&args[i]);if(!token)throw std::invalid_argument("expected object reference");a.emplace_back(ObjectRef{&object(*token),view(*token).read_only()});}
            else {if(p.passing==Passing::mutable_reference)throw std::invalid_argument("mutable native value references cannot be passed by JavaScript");a.push_back(native(*p.type,args[i]));}
        }
        auto result=view(t).read_only()?m.invoke(o,a):m.invoke(view(t).get(),a);
        if(m.return_passing()!=Passing::value){bool constant=m.return_passing()==Passing::const_reference;if(m.return_type().kind()==TypeKind::object)return find(m.return_type().object_reference_from_value(result,constant),constant);result=m.return_type().copy_reference(result,constant);}
        return script(m.return_type(),result);
    }
};
} // namespace lo6rs::scripting
