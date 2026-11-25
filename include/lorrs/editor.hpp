#pragma once
#include <lorrs/lists.hpp>
#include <lorrs/serialization.hpp>
#include <sstream>
namespace lorrs::editor {
class Session;
class Backend { public: virtual ~Backend()=default; virtual void present(Session&)=0; };
struct Field { Name name; const CType* type; std::any value; };
class Session {
    ObjectView selected_; std::vector<ObjectView> navigation_;
    std::unordered_map<std::string,ObjectView> objects_;
    struct Change { ObjectView object; const CProperty* property; std::any before,after; };
    std::vector<Change> undo_,redo_;
    Backend* backend_{};
    serialization::Context context() const { serialization::Context c; for(auto& [id,v]:objects_)if(v.alive())c.bind(id,v.get());return c; }
    const CProperty& property(std::string_view n) const {return selected().class_info().property(n);}
    void commit(const CProperty& p,std::any next) {
        auto& o=selected(); auto before=p.type().copy_value(p.address(o));
        // Reserve before mutation to avoid an allocation failure after an edit.
        undo_.reserve(undo_.size()+1);
        p.type().assign_value(p.address(o),next); undo_.push_back({selected_,&p,std::move(before),std::move(next)});redo_.clear();
    }
public:
    explicit Session(Backend* backend=nullptr):backend_(backend){}
    void present() { if(!backend_)throw std::logic_error("no editor backend");backend_->present(*this); }
    void present(Backend& backend) { backend.present(*this); }
    void bind(std::string id,CObject& o) {
        if(id.empty())throw std::invalid_argument("empty object identity");
        if(auto i=objects_.find(id);i!=objects_.end()&&i->second.alive())throw std::invalid_argument("duplicate object identity");
        for(auto& [key,v]:objects_)if(v.alive()&&v.identity()==&o)throw std::invalid_argument("object already bound");
        objects_.insert_or_assign(std::move(id),ObjectView(o));
    }
    void select(CObject& o){if(selected_.alive())navigation_.push_back(selected_);selected_=ObjectView(o);}
    void select(std::string_view id){select(objects_.at(std::string(id)).get());}
    CObject& selected() const {return selected_.get();}
    bool back(){while(!navigation_.empty()){auto v=navigation_.back();navigation_.pop_back();if(v.alive()){selected_=v;return true;}}return false;}
    std::vector<Field> fields() const {std::vector<Field> v;auto& o=selected();for(auto p:o.class_info().properties())v.push_back({p->name(),&p->type(),p->type().copy_value(p->address(o))});return v;}
    std::string text(std::string_view n) const {auto& p=property(n);std::ostringstream s;p.type().write(s,p.address(selected()),serialization::format<serialization::Text>(),context());return s.str();}
    void edit(std::string_view n,std::any next){commit(property(n),std::move(next));}
    void edit_text(std::string_view n,std::string_view value) {auto& p=property(n);std::istringstream s{std::string(value)};auto next=p.type().read_value(s,p.address(selected()),serialization::format<serialization::Text>(),context());s>>std::ws;if(s.peek()!=EOF)throw serialization::Error("trailing edit input");commit(p,std::move(next));}
    void edit_element(std::string_view n,std::size_t index,const std::any& next){
        auto& p=property(n);auto& type=p.type();auto ptr=p.address(selected());auto e=type.element_type();if(!e)throw std::invalid_argument("not a collection");
        auto before=type.copy_value(ptr);undo_.reserve(undo_.size()+1);
        try {e->assign_value(type.element_address(ptr,index),next);type.validate(ptr);auto after=type.copy_value(ptr);undo_.push_back({selected_,&p,std::move(before),std::move(after)});redo_.clear();}
        catch(...){type.assign_value(ptr,before);throw;}
    }
    void follow(std::string_view n){auto& p=property(n);auto target=p.type().object_target(p.address(selected()));if(!target)throw std::invalid_argument("no object reference");for(auto& [id,v]:objects_)if(v.alive()&&v.identity()==target){select(v.get());return;}throw std::invalid_argument("reference is not a bound live object");}
    bool undo(){if(undo_.empty())return false;auto& c=undo_.back();auto& o=c.object.get();redo_.reserve(redo_.size()+1);c.property->type().assign_value(c.property->address(o),c.before);redo_.push_back(std::move(c));undo_.pop_back();return true;}
    bool redo(){if(redo_.empty())return false;auto& c=redo_.back();auto& o=c.object.get();undo_.reserve(undo_.size()+1);c.property->type().assign_value(c.property->address(o),c.after);undo_.push_back(std::move(c));redo_.pop_back();return true;}
    std::any invoke(std::string_view n,const std::vector<std::any>& args){auto& o=selected();return o.class_info().method(n).invoke(o,args);}
};
// A deterministic textual backend and reference UI. GUI adapters can present
// the same operations without depending on any native widget abstractions.
class StreamBackend : public Backend {
    std::istream& in_;std::ostream& out_;
public:
    StreamBackend(std::istream& in,std::ostream& out):in_(in),out_(out){}
    void present(Session& s) override {
        for(std::string line;;){
            out_<<s.selected().class_info().name().human<<'\n';
            for(auto& f:s.fields()){out_<<f.name.programmatic<<" ("<<f.name.human<<") = ";try{out_<<s.text(f.name.programmatic);}catch(const std::exception&){out_<<"<unavailable>";}out_<<'\n';}
            out_<<"Commands: set NAME VALUE | follow NAME | back | undo | redo | quit\n";
            if(!std::getline(in_,line)||line=="quit")return;
            try {std::istringstream cmd(line);std::string op,n;cmd>>op;if(op=="set"){cmd>>n;std::string value;std::getline(cmd>>std::ws,value);s.edit_text(n,value);}else if(op=="follow"){cmd>>n;s.follow(n);}else if(op=="back")s.back();else if(op=="undo")s.undo();else if(op=="redo")s.redo();else out_<<"Unknown command\n";}catch(const std::exception& e){out_<<"Error: "<<e.what()<<'\n';}
        }
    }
};
} // namespace lorrs::editor
