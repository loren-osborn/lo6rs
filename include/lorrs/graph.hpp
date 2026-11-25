#pragma once
#include <lorrs/serialization.hpp>
#include <sstream>
namespace lorrs::serialization {
// Owns each reconstructed object exactly once; native pointer fields are borrowed.
class ObjectGraph {
    std::vector<std::unique_ptr<CObject>> nodes_;
    friend ObjectGraph read_graph(std::istream&,const Format&,const Context&);
public:
    std::size_t size() const noexcept {return nodes_.size();}
    CObject& at(std::size_t i) {return *nodes_.at(i);}
    const CObject& at(std::size_t i) const {return *nodes_.at(i);}
    CObject& root(){return at(0);}
    const CObject& root() const{return at(0);}
};
namespace detail {
inline void graph_string(std::ostream& s,const std::string& str,const Format& f,const Context& c){write_dispatch(static_cast<ConfiguredFormats*>(nullptr),f,s,str,c);}
inline std::string graph_string(std::istream& s,const Format& f,const Context& c){return read_dispatch<std::string>(static_cast<ConfiguredFormats*>(nullptr),f,s,c);}
inline void graph_budget(std::size_t& remaining,std::size_t bytes){if(bytes>remaining)throw Error("graph byte budget exceeded");remaining-=bytes;}
inline std::string graph_id(std::size_t i){return std::to_string(i+1);}
inline void graph_context(const Context& c){if(!c.objects.empty()||!c.const_objects.empty()||!c.object_ids.empty()||c.discover_object)throw Error("graph requires an independent identity context");}
inline const Name& graph_class_name(const CClassInfo& cls,const Context& c){if(auto i=c.profiles.find(&cls);i!=c.profiles.end()){auto& p=cls.profile(i->second);if(p.serialized_class_name)return *p.serialized_class_name;}return cls.name();}
inline const CClassInfo* graph_class(std::string_view name,const Format& f,const Context& c){const CClassInfo* result=nullptr;for(auto p:class_registry()){auto& n=graph_class_name(*p,c);if((f.human_readable?n.human:n.programmatic)==name){if(result)throw Error("ambiguous serialized class name");result=p;}}return result;}
struct GraphRecord {std::string cls,body;};
}
inline void write_graph(std::ostream& s,const CObject& root,const Format& f,const Context& options={}){
    detail::check_format(f);detail::graph_context(options);
    Context c=options;std::vector<const CObject*> nodes;std::unordered_map<const CObject*,std::string> ids;
    c.discover_object=[&](const CObject& o){if(auto it=ids.find(&o);it!=ids.end())return it->second;if(nodes.size()>=c.max_collection)throw Error("graph node limit exceeded");auto id=detail::graph_id(nodes.size());nodes.push_back(&o);ids.emplace(&o,id);return id;};
    c.discover_object(root);std::vector<detail::GraphRecord> records;auto remaining=c.max_graph_bytes;
    for(std::size_t i=0;i<nodes.size();++i){auto* node=nodes[i];auto& cls=node->class_info();if(c.allow_graph_class&&!c.allow_graph_class(cls))throw Error("graph class rejected");
        auto& names=detail::graph_class_name(cls,c);auto name=f.human_readable?names.human:names.programmatic;if(detail::graph_class(name,f,c)!=&cls)throw Error("ambiguous or unregistered graph class");
        std::ostringstream payload;write_object(payload,*node,f,c);auto body=std::move(payload).str();
        detail::graph_budget(remaining,name.size());detail::graph_budget(remaining,body.size());records.push_back({std::move(name),std::move(body)});
    }
    f.sequence_begin_write(s,records.size());
    for(auto& record:records){f.begin_write(s);f.field_write(s,"Class");detail::graph_string(s,record.cls,f,c);f.field_end_write(s);f.field_write(s,"Body");auto body_ctx=c;body_ctx.max_string=c.max_graph_bytes;detail::graph_string(s,record.body,f,body_ctx);f.field_end_write(s);f.end_write(s);f.sequence_item_write(s);}
    f.sequence_end_write(s);if(!s)throw Error("graph write failed");
}
inline ObjectGraph read_graph(std::istream& s,const Format& f,const Context& options={}){
    detail::check_format(f);detail::graph_context(options);Context c=options;
    auto n=f.sequence_begin_read(s);if(!n||n>c.max_collection)throw Error("invalid graph node count");
    ObjectGraph result;std::vector<std::string> bodies;auto remaining=c.max_graph_bytes;
    for(std::size_t i=0;i<n;++i){f.begin_read(s);f.field_read(s,"Class");auto name_ctx=c;name_ctx.max_string=std::min(c.max_string,remaining);auto name=detail::graph_string(s,f,name_ctx);detail::graph_budget(remaining,name.size());f.field_end_read(s);
        const CClassInfo* cls=detail::graph_class(name,f,c);
        if(!cls||!cls->constructible()||(c.allow_graph_class&&!c.allow_graph_class(*cls)))throw Error("unknown, nonconstructible or rejected graph class: "+name);
        f.field_read(s,"Body");auto body_ctx=c;body_ctx.max_string=remaining;auto body=detail::graph_string(s,f,body_ctx);detail::graph_budget(remaining,body.size());f.field_end_read(s);f.end_read(s);f.sequence_item_read(s);
        auto obj=cls->create();c.bind(detail::graph_id(i),*obj);result.nodes_.push_back(std::move(obj));bodies.push_back(std::move(body));
    }
    f.sequence_end_read(s);
    for(std::size_t i=0;i<n;++i){std::istringstream payload(bodies[i]);read_object(payload,result.at(i),f,c);if(f.human_readable)payload>>std::ws;if(payload.peek()!=EOF)throw Error("trailing graph body data");}
    return result;
}
} // namespace lorrs::serialization
