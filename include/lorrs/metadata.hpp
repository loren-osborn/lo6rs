#pragma once
#include <lorrs/editor.hpp>
#include <lorrs/resources.hpp>
namespace lorrs::metadata {
// Ordinary reflected, inspectable snapshot nodes, not writable registry entries.
struct Node final : CObject {
    std::string programmatic,human,kind;
    std::vector<std::string> details;
    std::vector<const Node*> children,references;
    LORRS_DECLARE_CLASS(Node,CObject);
};
inline const CClassInfo& Node::static_class_info(){
    static const auto info=[](){auto p=std::make_unique<CClassInfo>(Name{"lorrs::metadata::Node","Metadata Node"},&CObject::static_class_info());
        p->add_property(Name{"programmatic","Programmatic Name"},&Node::programmatic,string_type());
        p->add_property(Name{"human","Human-readable Name"},&Node::human,string_type());
        p->add_property(Name{"kind","Kind"},&Node::kind,string_type());
        p->add_property(Name{"details","Details"},&Node::details,sequence_type<std::string>(string_type()));
        p->add_property(Name{"children","Children"},&Node::children,sequence_type<const Node*>(object_pointer_type<const Node>(false)));
        p->add_property(Name{"references","References"},&Node::references,sequence_type<const Node*>(object_pointer_type<const Node>(false)));
        lorrs::detail::register_class(*p);return p;}();return *info;
}
namespace detail {inline const auto* const node_registration=&Node::static_class_info();}
class Snapshot {
    memory::Vector<std::unique_ptr<Node>> nodes_;
    memory::UnorderedMap<const CClassInfo*,Node*> classes_;
    memory::UnorderedMap<const CListBase*,Node*> lists_;
    Node& make(std::string p,std::string h,std::string k,Node* parent=nullptr){auto n=std::make_unique<Node>();n->programmatic=std::move(p);n->human=std::move(h);n->kind=std::move(k);auto& r=*n;nodes_.push_back(std::move(n));if(parent)parent->children.push_back(&r);return r;}
    Node& make(const Name& n,std::string k,Node& parent){return make(std::string(n.programmatic),std::string(n.human),std::move(k),&parent);}
    static std::string kind_name(TypeKind k){switch(k){case TypeKind::value:return "value";case TypeKind::integer:return "integer";case TypeKind::floating:return "floating";case TypeKind::pointer:return "pointer";case TypeKind::reference:return "reference";case TypeKind::array:return "array";case TypeKind::sequence:return "sequence";case TypeKind::list_item:return "list item";case TypeKind::object:return "object";case TypeKind::optional:return "optional";case TypeKind::enumeration:return "enumeration";case TypeKind::void_type:return "void";}return "unknown";}
    void type(const CType& t,Node& parent){auto& n=make("type",kind_name(t.kind()),"type",&parent);n.details={"native size: "+std::to_string(t.size()),"alignment: "+std::to_string(t.alignment()),"nullable: "+std::string(t.nullable()?"yes":"no"),"pointee const: "+std::string(t.pointee_const()?"yes":"no")};
        if(auto b=t.numeric_bounds()){n.details.push_back("minimum: "+std::to_string(b->minimum));n.details.push_back("maximum: "+std::to_string(b->maximum));}
        for(auto& choice:t.choices())make(choice,"choice",n);
        if(auto cls=t.referenced_class();cls&&classes_.contains(cls))n.references.push_back(classes_.at(cls));
        if(auto list=t.target_list();list&&lists_.contains(list))n.references.push_back(lists_.at(list));
        if(auto e=t.element_type())type(*e,n);
    }
public:
    explicit Snapshot(const resources::ResourceManager* resource_manager=nullptr){auto& root=make("lorrs","LORRS Metadata","registry");auto& classes=make("classes","Classes","registry",&root);auto& lists=make("lists","Lists","registry",&root);auto& formats=make("formats","Serialization Formats","registry",&root);
        for(auto cls:class_registry())classes_.emplace(cls,&make(cls->name(),"class",classes));
        // Resolve lazily constructed list accessors before taking the registry snapshot.
        auto prepare=[&](auto&& self,const CType& t)->void{(void)t.target_list();if(auto e=t.element_type())self(self,*e);};
        for(auto cls:class_registry()){for(auto& p:cls->own_properties())prepare(prepare,p.type());for(auto& m:cls->own_methods()){prepare(prepare,m.return_type());for(auto& a:m.parameters())prepare(prepare,*a.type);}for(auto& p:cls->profiles())for(auto& f:p.fields)if(f.type)prepare(prepare,*f.type);}
        // Snapshot current registry entries.
        auto registered_lists=list_registry();for(auto list:registered_lists)lists_.emplace(list,&make(list->name(),"list",lists));
        for(auto cls:class_registry()){auto& n=*classes_.at(cls);n.details.push_back(cls->constructible()?"constructible":"not constructible");if(auto p=cls->parent())n.references.push_back(classes_.at(p));
            for(auto& prop:cls->own_properties()){auto& p=make(prop.name(),"property",n);type(prop.type(),p);}
            for(auto& method:cls->own_methods()){auto& m=make(method.name(),"method",n);m.details.push_back(method.is_const()?"const":"mutable");auto& r=make("return","Return","result",&m);type(method.return_type(),r);std::size_t i=0;for(auto& arg:method.parameters()){auto name=std::to_string(i++);auto& a=make("arg"+name,"Argument "+name,"parameter",&m);type(*arg.type,a);}}
            for(auto& profile:cls->profiles()){auto& p=make(profile.name,"compatibility profile",n);if(profile.serialized_class_name)p.details.push_back("serialized class: "+std::string(profile.serialized_class_name->human)+" / "+std::string(profile.serialized_class_name->programmatic));for(auto& field:profile.fields){auto& f=make(field.property.empty()?field.human:field.property,field.human,"serialized field",&p);if(field.type)type(*field.type,f);}}
        }
        for(auto list:registered_lists){auto& n=*lists_.at(list);type(list->element_type(),n);for(auto id:list->ids()){auto& item=make(list->item_name(id),"list entry",n);item.details.push_back("index: "+std::to_string(id));if(auto catalog=dynamic_cast<const resources::CResourceList*>(list)){item.details.push_back("retain count: "+std::to_string(catalog->count(id)));item.details.push_back(catalog->resident(id)?"resident":"not resident");}}}
        for(auto f:serialization::formats())make(std::string(f->id),std::string(f->label),"format",&formats);
        if(resource_manager){auto& resources=make("resources","Resources","registry",&root);auto info=resource_manager->snapshot();memory::Vector<Node*> entries;for(auto& r:info){auto& n=make(r.name,"resource",resources);n.details={"bytes: "+std::to_string(r.bytes),"retain count: "+std::to_string(r.retain_count),"external retain count: "+std::to_string(r.external_count),r.resident?"resident":"not resident",r.queued?"queued":"not queued"};entries.push_back(&n);}for(auto& r:info)for(auto d:r.dependencies)entries.at(r.id.slot)->references.push_back(entries.at(d.slot));}
    }
    const Node& root() const {return *nodes_.front();}
    void attach(editor::Session& session,std::string prefix="metadata") const {for(std::size_t i=0;i<nodes_.size();++i)session.bind(prefix+"/"+std::to_string(i),std::as_const(*nodes_[i]));session.select(root());}
};
} // namespace lorrs::metadata
