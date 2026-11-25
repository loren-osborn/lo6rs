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
    std::vector<std::unique_ptr<CObject>> owned_;
    struct Change { ObjectView object; const CProperty* property; std::any before,after; };
    std::vector<Change> undo_,redo_;
    Backend* backend_{};
    serialization::Context context() const { serialization::Context c; for(auto& [id,v]:objects_)if(v.alive()){if(v.read_only())c.bind(id,v.read());else c.bind(id,v.get());}return c; }
    const CProperty& property(std::string_view n) const {return inspect().class_info().property(n);}
    static void assign_transaction(const CProperty& p,CObject& o,const std::any& next,const std::any& before){
        try{p.type().assign_value(p.address(o),next);}catch(...){try{p.type().restore_value(p.address(o),before);}catch(...){throw std::runtime_error("editor rollback failed: native assignment threw");}throw;}
    }
    void commit(const CProperty& p,std::any next) {
        auto& o=selected(); auto before=p.type().copy_value(p.address(o));
        // Reserve before mutation to avoid an allocation failure after an edit.
        undo_.reserve(undo_.size()+1);
        assign_transaction(p,o,next,before); undo_.push_back({selected_,&p,std::move(before),std::move(next)});redo_.clear();
    }
public:
    explicit Session(Backend* backend=nullptr):backend_(backend){}
    void present() { if(!backend_)throw std::logic_error("no editor backend");backend_->present(*this); }
    void present(Backend& backend) { backend.present(*this); }
    void bind_view(std::string id,ObjectView view) {
        auto& o=view.read();
        if(id.empty())throw std::invalid_argument("empty object identity");
        if(auto i=objects_.find(id);i!=objects_.end()&&i->second.alive())throw std::invalid_argument("duplicate object identity");
        for(auto& [key,v]:objects_)if(v.alive()&&v.identity()==&o)throw std::invalid_argument("object already bound");
        objects_.insert_or_assign(std::move(id),view);
    }
    void bind(std::string id,CObject& o){bind_view(std::move(id),ObjectView(o));}
    void bind(std::string id,const CObject& o){bind_view(std::move(id),ObjectView(o));}
    std::vector<std::string> object_names() const {std::vector<std::string> result;for(auto& [id,v]:objects_)if(v.alive())result.push_back(id);std::sort(result.begin(),result.end());return result;}
    CObject& create(std::string_view class_name,std::string id){
        for(auto cls:class_registry())if(cls->name().programmatic==class_name){auto obj=cls->create();owned_.reserve(owned_.size()+1);bind(std::move(id),*obj);owned_.push_back(std::move(obj));select(*owned_.back());return *owned_.back();}
        throw std::out_of_range("unknown class");
    }
    // Copies reflected values, not unregistered state or referred-to objects.
    CObject& duplicate(std::string id){auto& source=inspect();auto obj=source.class_info().create();for(auto p:source.class_info().properties()){auto v=p->type().copy_value(p->address(source));p->type().assign_value(p->address(*obj),v);}owned_.reserve(owned_.size()+1);bind(std::move(id),*obj);owned_.push_back(std::move(obj));select(*owned_.back());return *owned_.back();}
    std::vector<std::pair<std::int32_t,Name>> list_choices(std::string_view n) const {auto& t=property(n).type();if(t.kind()!=TypeKind::list_item)throw std::invalid_argument("not a list reference");auto list=t.target_list();std::vector<std::pair<std::int32_t,Name>> result;for(auto id:list->ids())result.emplace_back(id,list->item_name(id));return result;}
    void choose_list_item(std::string_view n,std::int32_t id){auto& p=property(n);commit(p,p.type().list_value(id));}
    std::vector<std::string> object_choices(std::string_view n) const {auto& t=property(n).type();if(t.kind()!=TypeKind::pointer||!t.class_accessor())throw std::invalid_argument("not an object reference");std::vector<std::string> result;for(auto& [id,v]:objects_)if(v.alive()&&(!v.read_only()||t.pointee_const())&&v.read().class_info().is_a(*t.referenced_class()))result.push_back(id);std::sort(result.begin(),result.end());return result;}
    void choose_object(std::string_view n,std::optional<std::string_view> id){auto& p=property(n);if(!id){commit(p,p.type().object_value(nullptr));return;}auto& v=objects_.at(std::string(*id));commit(p,p.type().object_value(&v.read(),v.read_only()));}
    void select_view(ObjectView view){(void)view.read();if(selected_.alive())navigation_.push_back(selected_);selected_=view;}
    void select(CObject& o){select_view(ObjectView(o));}
    void select(const CObject& o){select_view(ObjectView(o));}
    void select(std::string_view id){select_view(objects_.at(std::string(id)));}
    CObject& selected() const {return selected_.get();}
    const CObject& inspect() const {return selected_.read();}
    bool read_only() const noexcept {return selected_.read_only();}
    bool back(){while(!navigation_.empty()){auto v=navigation_.back();navigation_.pop_back();if(v.alive()){selected_=v;return true;}}return false;}
    std::vector<Field> fields() const {std::vector<Field> v;auto& o=inspect();for(auto p:o.class_info().properties())v.push_back({p->name(),&p->type(),p->type().copy_value(p->address(o))});return v;}
    std::string text(std::string_view n) const {auto& p=property(n);std::ostringstream s;p.type().write(s,p.address(inspect()),serialization::format<serialization::Text>(),context());return s.str();}
    void edit(std::string_view n,std::any next){commit(property(n),std::move(next));}
    void edit_text(std::string_view n,std::string_view value) {auto& p=property(n);std::istringstream s{std::string(value)};auto next=p.type().read_value(s,p.address(selected()),serialization::format<serialization::Text>(),context());s>>std::ws;if(s.peek()!=EOF)throw serialization::Error("trailing edit input");commit(p,std::move(next));}
    void edit_path(std::string_view n,std::span<const std::size_t> path,const std::any& next){
        auto& p=property(n);auto replace=[&](auto&& self,const CType& type,const std::any& value,std::span<const std::size_t> indices)->std::any{
            if(indices.empty())return next;
            auto e=type.element_type();if(!e)throw std::invalid_argument("not a collection");auto items=type.elements(value);auto& item=items.at(indices.front());item=self(self,*e,item,indices.subspan(1));return type.compose(items);
        };commit(p,replace(replace,p.type(),p.type().copy_value(p.address(selected())),path));
    }
    void edit_path(std::string_view n,std::initializer_list<std::size_t> path,const std::any& next){edit_path(n,std::span<const std::size_t>(path.begin(),path.size()),next);}
    void edit_element(std::string_view n,std::size_t index,const std::any& next){edit_path(n,{index},next);}
    void insert_element(std::string_view n,std::size_t index,const std::any& next){auto& p=property(n);auto items=p.type().elements(p.type().copy_value(p.address(selected())));if(index>items.size())throw std::out_of_range("collection index");items.insert(items.begin()+index,next);commit(p,p.type().compose(items));}
    void erase_element(std::string_view n,std::size_t index){auto& p=property(n);auto items=p.type().elements(p.type().copy_value(p.address(selected())));if(index>=items.size())throw std::out_of_range("collection index");items.erase(items.begin()+index);commit(p,p.type().compose(items));}
    void follow_path(std::string_view n,std::span<const std::size_t> path){auto& p=property(n);auto type=&p.type();auto value=p.address(inspect());for(auto index:path){if(!type->element_type())throw std::invalid_argument("not a collection");value=type->element_address(value,index);type=type->element_type();}auto target=type->object_target(value);if(!target)throw std::invalid_argument("no object reference");for(auto& [id,v]:objects_)if(v.alive()&&v.identity()==target){if(read_only()||type->pointee_const()||v.read_only())select(v.read());else select_view(v);return;}throw std::invalid_argument("reference is not a bound live object");}
    void follow_path(std::string_view n,std::initializer_list<std::size_t> path){follow_path(n,std::span<const std::size_t>(path.begin(),path.size()));}
    void follow(std::string_view n){follow_path(n,{});}
    bool undo(){if(undo_.empty())return false;auto& c=undo_.back();auto& o=c.object.get();redo_.reserve(redo_.size()+1);auto current=c.property->type().copy_value(c.property->address(o));assign_transaction(*c.property,o,c.before,current);redo_.push_back(std::move(c));undo_.pop_back();return true;}
    bool redo(){if(redo_.empty())return false;auto& c=redo_.back();auto& o=c.object.get();undo_.reserve(undo_.size()+1);auto current=c.property->type().copy_value(c.property->address(o));assign_transaction(*c.property,o,c.after,current);undo_.push_back(std::move(c));redo_.pop_back();return true;}
    std::any invoke(std::string_view n,const std::vector<std::any>& args){auto& o=inspect();auto& m=o.class_info().method(n);return read_only()?m.invoke(o,args):m.invoke(selected(),args);}
    std::string invoke_text(std::string_view n,std::istream& input){
        auto& m=inspect().class_info().method(n);std::vector<std::any> args;auto c=context();auto& f=serialization::format<serialization::Text>();
        for(auto& p:m.parameters()){if(p.passing==Passing::mutable_reference)throw std::invalid_argument("text method editor cannot supply native mutable reference");args.push_back(p.type->read_default(input,f,c));}
        input>>std::ws;if(input.peek()!=EOF)throw std::invalid_argument("trailing method input");auto result=invoke(n,args);
        if(m.return_passing()!=Passing::value)result=m.return_type().copy_reference(result,m.return_passing()==Passing::const_reference);
        std::ostringstream out;m.return_type().write_value(out,result,f,c);return out.str();
    }
};
// Shared semantic commands. A terminal backend can expose the command model;
// graphical backends may also perform typed edits using their own widgets.
struct CommandResult { bool keep_open=true; std::string message; };
class CommandModel {
    Session& session_;
public:
    explicit CommandModel(Session& s):session_(s){}
    std::vector<std::string> rows() const {
        std::vector<std::string> lines{session_.inspect().class_info().name().human};
        for(auto& f:session_.fields()) {std::string line=f.name.programmatic+" ("+f.name.human+") = ";try{line+=session_.text(f.name.programmatic);}catch(const std::exception&){line+="<unavailable>";}lines.push_back(std::move(line));}
        std::string objects="Objects:";for(auto& id:session_.object_names())objects+=" "+id;lines.push_back(std::move(objects));
        for(auto list:list_registry()){std::string row="List "+list->name().human+":";for(auto id:list->ids())row+=" "+list->item_name(id).human;lines.push_back(std::move(row));}
        std::string methods="Methods:";for(auto m:session_.inspect().class_info().methods())methods+=" "+m->name().programmatic;lines.push_back(std::move(methods));
        return lines;
    }
    static constexpr std::string_view help="set NAME VALUE | follow NAME [INDEX ...] | select ID | create CLASS ID | duplicate ID | call NAME ARGS | back | undo | redo | list | quit";
    CommandResult execute(std::string_view line){
        try {std::istringstream cmd{std::string(line)};std::string op,n;cmd>>op;
            if(op=="quit")return {false,{}};
            if(op=="set"){cmd>>n;std::string value;std::getline(cmd>>std::ws,value);session_.edit_text(n,value);}
            else if(op=="follow"){cmd>>n;std::vector<std::size_t> path;for(std::string token;cmd>>token;){std::size_t index{};auto r=std::from_chars(token.data(),token.data()+token.size(),index);if(r.ec!=std::errc{}||r.ptr!=token.data()+token.size())throw std::invalid_argument("invalid path index");path.push_back(index);}session_.follow_path(n,path);}
            else if(op=="select"){cmd>>n;session_.select(n);}
            else if(op=="create"){std::string id;cmd>>n>>id;session_.create(n,id);}
            else if(op=="duplicate"){cmd>>n;session_.duplicate(n);}
            else if(op=="call"){cmd>>n;return {true,session_.invoke_text(n,cmd)};}
            else if(op=="back")session_.back();else if(op=="undo")session_.undo();else if(op=="redo")session_.redo();else if(op=="list"||op.empty()){}else return {true,"Unknown command"};
            return {true,{}};
        }catch(const std::exception& e){return {true,std::string("Error: ")+e.what()};}
    }
};
class StreamBackend : public Backend {
    std::istream& in_;std::ostream& out_;
public:
    StreamBackend(std::istream& in,std::ostream& out):in_(in),out_(out){}
    void present(Session& s) override {
        CommandModel model(s);for(std::string line;;){for(auto& row:model.rows())out_<<row<<'\n';out_<<CommandModel::help<<'\n';if(!std::getline(in_,line))return;auto result=model.execute(line);if(!result.keep_open)return;if(!result.message.empty())out_<<result.message<<'\n';}
    }
};
} // namespace lorrs::editor
