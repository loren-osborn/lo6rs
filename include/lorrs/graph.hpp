#pragma once
#include <lorrs/serialization.hpp>
#include <sstream>
namespace lorrs::serialization {
// Owns a shared reference to each reconstructed node. Raw pointer fields remain borrowed.
class ObjectGraph {
    std::vector<std::shared_ptr<CObject>> nodes_;
    friend ObjectGraph read_graph(std::istream&,const Format&,const Context&);
public:
    std::size_t size() const noexcept {return nodes_.size();}
    CObject& at(std::size_t i) {return *nodes_.at(i);}
    const CObject& at(std::size_t i) const {return *nodes_.at(i);}
    CObject& root(){return at(0);}
    const CObject& root() const{return at(0);}
    std::shared_ptr<CObject> shared_at(std::size_t i){return nodes_.at(i);}
    std::shared_ptr<const CObject> shared_at(std::size_t i)const{return nodes_.at(i);}
    std::shared_ptr<CObject> shared_root(){return shared_at(0);}
    std::shared_ptr<const CObject> shared_root()const{return shared_at(0);}
};
namespace detail {
inline void graph_string(std::ostream& s,const std::string& str,const Format& f,const Context& c){write_dispatch(static_cast<ConfiguredFormats*>(nullptr),f,s,str,c);}
inline std::string graph_string(std::istream& s,const Format& f,const Context& c){return read_dispatch<std::string>(static_cast<ConfiguredFormats*>(nullptr),f,s,c);}
// No seeking or buffering ahead: consecutive graphs can share a transport.
class LimitedOutput final : public std::streambuf {
    std::streambuf* target_;std::size_t& remaining_;
protected:
    int_type overflow(int_type ch) override {if(traits_type::eq_int_type(ch,traits_type::eof()))return traits_type::not_eof(ch);if(!remaining_)return traits_type::eof();auto result=target_->sputc(traits_type::to_char_type(ch));if(!traits_type::eq_int_type(result,traits_type::eof()))--remaining_;return result;}
    std::streamsize xsputn(const char* p,std::streamsize n) override {if(n<0||static_cast<std::size_t>(n)>remaining_)return 0;auto done=target_->sputn(p,n);remaining_-=static_cast<std::size_t>(done);return done;}
public:
    LimitedOutput(std::streambuf* target,std::size_t& remaining):target_(target),remaining_(remaining){}
};
class LimitedInput final : public std::streambuf {
    std::streambuf* source_;std::size_t remaining_;
protected:
    int_type underflow() override {return remaining_?source_->sgetc():traits_type::eof();}
    int_type uflow() override {if(!remaining_)return traits_type::eof();auto ch=source_->sbumpc();if(!traits_type::eq_int_type(ch,traits_type::eof()))--remaining_;return ch;}
    std::streamsize xsgetn(char* p,std::streamsize n) override {if(n<=0)return 0;auto take=std::min(static_cast<std::size_t>(n),remaining_);auto done=source_->sgetn(p,static_cast<std::streamsize>(take));remaining_-=static_cast<std::size_t>(done);return done;}
public:
    LimitedInput(std::streambuf* source,std::size_t remaining):source_(source),remaining_(remaining){}
};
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
    for(std::size_t i=0;i<nodes.size();++i){auto* node=nodes[i];auto& cls=node->class_info();if(!cls.constructible()||(c.allow_graph_class&&!c.allow_graph_class(cls)))throw Error("nonconstructible or rejected graph class");
        auto& names=detail::graph_class_name(cls,c);auto name=f.human_readable?names.human:names.programmatic;if(detail::graph_class(name,f,c)!=&cls)throw Error("ambiguous or unregistered graph class");
        if(name.size()>remaining||name.size()>c.max_string)throw Error("graph class name limit exceeded");
        remaining-=name.size();
        std::stringbuf buffer;detail::LimitedOutput bounded(&buffer,remaining);std::ostream payload(&bounded);write_object(payload,*node,f,c);records.push_back({std::move(name),buffer.str()});
    }
    if(!s)throw Error("graph output stream is invalid");
    remaining=c.max_graph_bytes;detail::LimitedOutput bounded(s.rdbuf(),remaining);std::ostream out(&bounded);
    f.begin_write(out);f.field_write(out,"Classes");f.sequence_begin_write(out,records.size());
    for(auto& record:records){detail::graph_string(out,record.cls,f,c);f.sequence_item_write(out);}f.sequence_end_write(out);f.field_end_write(out);
    f.field_write(out,"Objects");f.sequence_begin_write(out,records.size());
    for(auto& record:records){detail::literal(out,record.body);f.sequence_item_write(out);}f.sequence_end_write(out);f.field_end_write(out);f.end_write(out);
    if(!out)throw Error("graph write failed or byte budget exceeded");
}
inline ObjectGraph read_graph(std::istream& s,const Format& f,const Context& options={}){
    detail::check_format(f);detail::graph_context(options);Context c=options;if(!s)throw Error("graph input stream is invalid");
    detail::LimitedInput bounded(s.rdbuf(),c.max_graph_bytes);std::istream in(&bounded);
    f.begin_read(in);f.field_read(in,"Classes");auto n=f.sequence_begin_read(in);if(!n||n>c.max_collection)throw Error("invalid graph node count");
    ObjectGraph result;
    for(std::size_t i=0;i<n;++i){auto name=detail::graph_string(in,f,c);auto cls=detail::graph_class(name,f,c);if(!cls||!cls->constructible()||(c.allow_graph_class&&!c.allow_graph_class(*cls)))throw Error("unknown, nonconstructible or rejected graph class: "+name);
        std::shared_ptr<CObject> obj=cls->create();c.bind(detail::graph_id(i),*obj);result.nodes_.push_back(std::move(obj));f.sequence_item_read(in);
    }
    f.sequence_end_read(in);f.field_end_read(in);f.field_read(in,"Objects");if(f.sequence_begin_read(in)!=n)throw Error("graph body count mismatch");
    // Preserve construction-time state for graph-wide rollback, including
    // breaking any newly introduced shared ownership cycles on parse failure.
    struct Snapshot{CObject* object;const CProperty* property;std::any value;};
    std::vector<Snapshot> initial;
    for(auto& node:result.nodes_)for(auto p:node->class_info().properties())initial.push_back({node.get(),p,p->type().copy_value(p->address(*node))});
    try{
        for(std::size_t i=0;i<n;++i){read_object(in,result.at(i),f,c);f.sequence_item_read(in);}
        f.sequence_end_read(in);f.field_end_read(in);f.end_read(in);if(in.bad()||in.fail())throw Error("graph read failed or byte budget exceeded");
    }catch(...){for(auto i=initial.rbegin();i!=initial.rend();++i)i->property->restore(*i->object,i->value);throw;}
    return result;
}
} // namespace lorrs::serialization
