#pragma once
#include <lorrs/lists.hpp>
#include <array>
#include <exception>
#include <tuple>

namespace lorrs::resources {
namespace catalog_detail {
// A synchronous load transaction spans all catalogs reached by the outermost
// dereference. Only newly staged payloads are enlisted; existing residents are
// never rolled back. The master list establishes a DAG of dependency tags.
class LoadTransaction {
    struct Participant {CResourceList* list;void (*finish)(CResourceList&,bool) noexcept;};
    std::vector<Participant> participants_;
public:
    std::exception_ptr error;
    void enlist(CResourceList& list,void (*finish)(CResourceList&,bool) noexcept){
        for(auto& p:participants_)if(p.list==&list)return;
        participants_.push_back({&list,finish});
    }
    void finish(bool success) noexcept {
        auto previous=std::exchange(active_purge,!success);
        // Rollback in dependent-first order, even if a prerequisite was
        // enlisted before another of its dependents. No allocation on failure.
        while(!participants_.empty()){
            auto candidate=participants_.begin();
            for(;candidate!=participants_.end();++candidate){
                bool dependent=false;
                for(auto& p:participants_)if(p.list!=candidate->list&&p.list->tag_type()!=candidate->list->tag_type()&&p.list->permits(candidate->list->tag_type())){dependent=true;break;}
                if(!dependent)break;
            }
            // A master catalog rejects cyclic inter-list declarations at
            // compile time. Still release staged objects if used without one.
            if(candidate==participants_.end())candidate=participants_.begin();
            auto p=*candidate;participants_.erase(candidate);p.finish(*p.list,success);
        }
        active_purge=previous;
    }
};
inline thread_local LoadTransaction* active_transaction=nullptr;
struct TransactionScope {
    LoadTransaction local;bool outer=active_transaction==nullptr;
    TransactionScope(){if(outer)active_transaction=&local;}
    ~TransactionScope(){if(outer)active_transaction=nullptr;}
    LoadTransaction& transaction()const noexcept{return *active_transaction;}
};
}
// Visit must enumerate each actual, counted same-list reference in a payload
// exactly once. No lookup or loading is performed by the visitor.
template<class T,class Tag,bool Dynamic,class Order=Asciibetical,bool Permanent=false>
class BasicResourceList final:public CResourceList {
public:
    using tag=Tag;using payload_type=T;using Loader=std::function<std::unique_ptr<T>()>;
    using Visit=std::function<void(std::int32_t)>;using Edges=std::function<void(const T&,const Visit&)>;
    // Only staged initializers receive this explicit access to constructed
    // but not necessarily initialized peers. It is valid during that callback.
    class LinkContext {
        BasicResourceList& list_;
        explicit LinkContext(BasicResourceList& list):list_(list){}
        friend class BasicResourceList;
    public:
        LinkContext(const LinkContext&)=delete;
        LinkContext& operator=(const LinkContext&)=delete;
        T& link(std::int32_t i){return list_.load_resource(i,true);}
    };
    using Initializer=std::function<void(T&,LinkContext&)>;
    static constexpr bool dynamic=Dynamic, permanent=Permanent;
private:
    struct Entry {Name name;std::uint32_t count{};std::unique_ptr<T> object;Loader load;Initializer initialize;bool loading{},purging{},pending{},ready{};std::int32_t previous=-1,next=-1;bool queued{};};
    std::vector<std::unique_ptr<Entry>> entries_;
    using Hash=std::unordered_map<std::string,std::int32_t,StringHash,std::equal_to<>>;
    Hash programmatic_,human_;std::vector<std::int32_t> order_;
    TypedType<std::unique_ptr<T>> element_=value_type<std::unique_ptr<T>>();Order comparator_{};Edges edges_;bool sealed_{},purging_{};
    std::vector<std::int32_t> staged_;
    static constexpr bool track_candidates=!Permanent&&same_list_policy<Tag> ==SameList::prohibited;
    std::int32_t candidate_head_=-1;
    std::size_t candidates_{};
    void unlink_candidate(std::int32_t i) noexcept {
        if constexpr(!Permanent){auto& e=slot(i);if(!e.queued)return;
            if(e.previous<0)candidate_head_=e.next;else slot(e.previous).next=e.next;
            if(e.next>=0)slot(e.next).previous=e.previous;
            e.previous=e.next=-1;e.queued=false;--candidates_;
        }
    }
    void update_candidate(std::int32_t i) noexcept {
        if constexpr(!Permanent){auto& e=slot(i);
            // Non-cyclic catalogs track zero-count residents; cyclic catalogs
            // track every resident, regardless of its incoming reference count.
            if(!e.object||(track_candidates&&e.count)||e.pending||e.purging){unlink_candidate(i);return;}
            if(e.queued)return;
            e.next=candidate_head_;e.previous=-1;e.queued=true;
            if(candidate_head_>=0)slot(candidate_head_).previous=i;
            candidate_head_=i;++candidates_;
        }
    }
    void finish_load(bool success) noexcept {
        if(!success){
            // No allocation during rollback, and all pending members are
            // inaccessible before any destructor runs. Releases remain legal.
            auto previous=std::exchange(catalog_detail::active_purge,true);
            for(auto i:staged_)slot(i).purging=true;
            for(auto i:staged_)slot(i).object.reset();
            for(auto i:staged_)slot(i).purging=false;
            catalog_detail::active_purge=previous;
        }
        for(auto i:staged_){auto& e=slot(i);e.pending=e.ready=e.loading=false;update_candidate(i);}
        staged_.clear();
    }
    T& load_resource(std::int32_t i,bool link){
        catalog_detail::check_dependency(*this);auto& e=live(i);
        if(e.purging||purging_)throw std::logic_error("dereference during purge");
        if(e.object){
            if(!e.pending||e.ready)return *e.object;
            if(link&&catalog_detail::active_loader==this&&e.initialize)return *e.object;
            throw std::logic_error("ordinary dereference of unfinished resource");
        }
        if(e.loading)throw std::logic_error("recursive resource dereference during construction");
        catalog_detail::TransactionScope transaction;
        auto& state=transaction.transaction();
        try{
            state.enlist(*this,[](CResourceList& list,bool success) noexcept{static_cast<BasicResourceList&>(list).finish_load(success);});
            staged_.push_back(i);e.loading=e.pending=true;
            {
                catalog_detail::LoadingScope scope(this);
                auto next=e.load();if(!next)throw std::runtime_error("resource loader returned null");
                e.object=std::move(next);
                if(e.initialize){LinkContext context(*this);e.initialize(*e.object,context);}
                e.ready=true;e.loading=false;
            }
            if(transaction.outer){if(state.error)std::rethrow_exception(state.error);state.finish(true);}
            return *e.object;
        }catch(...){
            if(!state.error)state.error=std::current_exception();
            if(transaction.outer)state.finish(false);
            throw;
        }
    }
    Entry& slot(std::int32_t i) const {if(i<0||static_cast<std::size_t>(i)>=entries_.size())throw std::out_of_range("invalid resource index");return *entries_[static_cast<std::size_t>(i)];}
    Entry& live(std::int32_t i) const {auto& e=slot(i);if(e.count==deleted_refcount)throw std::out_of_range("deleted resource index");return e;}
    bool before(std::int32_t a,std::int32_t b)const {auto& x=slot(a).name;auto& y=slot(b).name;if(comparator_(x,y))return true;if(comparator_(y,x))return false;return a<b;}
    void check_mutation()const{catalog_detail::check_mutation();if(purging_)throw std::logic_error("resource catalog mutation during purge");}
    struct PurgeScope {bool& flag;explicit PurgeScope(bool& f):flag(f){if(f)throw std::logic_error("recursive purge");f=true;}~PurgeScope(){flag=false;}};
    void destroy_group(const std::vector<std::int32_t>& doomed){
        std::vector<std::unique_ptr<T>> objects;objects.reserve(doomed.size());
        for(auto i:doomed){auto& e=live(i);unlink_candidate(i);e.purging=true;objects.push_back(std::move(e.object));}
        // Detach the whole group before calling any destructors. Destructors
        // may release retained indices, but must not dereference purged peers.
        objects.clear();for(auto i:doomed)live(i).purging=false;
    }
public:
    explicit BasicResourceList(Name n,Edges edges={},Order order={}):CResourceList(std::move(n)),comparator_(std::move(order)),edges_(std::move(edges)){
        if constexpr(same_list_policy<Tag>!=SameList::prohibited&&!Permanent){if(!edges_){if constexpr(std::derived_from<T,CObject>)edges_=[this](const T& obj,const Visit& visit){visit_owned_resource_references(obj,[&](const CListBase& list,std::int32_t index){if(&list==this)visit(index);});};else throw std::invalid_argument("same-list dependencies require an edge visitor");}}
    }
    ~BasicResourceList() override {
        // The application must destroy external index values before their catalog,
        // and catalogs in dependent-first order. Keep all entries alive while
        // destructors release references, including same-list cycles.
        for(auto& e:entries_)e->purging=true;
        for(auto& e:entries_)e->object.reset();
    }
    std::type_index tag_type()const noexcept override{return typeid(Tag);}
    bool permits(std::type_index t)const noexcept override{return t==typeid(Tag)?same_list_policy<Tag>!=SameList::prohibited:catalog_detail::permits_tag(t,typename Tag::dependencies{});}
    void seal(){check_mutation();sealed_=true;}
    bool sealed()const noexcept{return sealed_;}
    std::size_t purge_candidate_count()const noexcept requires(track_candidates){return candidates_;}
    std::size_t resident_count()const noexcept requires(!Permanent&&!track_candidates){return candidates_;}
    std::size_t size()const noexcept override{return order_.size();}
    std::size_t extent()const noexcept override{return entries_.size();}
    bool valid_id(std::int32_t i)const noexcept override{return i>=0&&static_cast<std::size_t>(i)<entries_.size()&&entries_[i]->count!=deleted_refcount;}
    bool deleted(std::int32_t i)const{return slot(i).count==deleted_refcount;}
    const Name& item_name(std::int32_t i)const override{return live(i).name;}
    std::int32_t find_id(std::string_view s,bool human=false)const override{auto& h=human?human_:programmatic_;auto i=h.find(s);if(i==h.end())throw std::out_of_range("unknown resource name");return i->second;}
    const std::vector<std::int32_t>& ordered_ids()const noexcept override{return order_;}
    const CType& element_type()const noexcept override{return *element_;}
    const void* item_address(std::int32_t i)const override{auto& e=live(i);if(e.pending)throw std::logic_error("resource not published");return &e.object;}
    std::uint32_t count(std::int32_t i)const override{return slot(i).count;}
    bool resident(std::int32_t i)const override{auto& e=slot(i);return bool(e.object)&&!e.pending;}
    std::int32_t append(Name n,Loader load){return append_impl(std::move(n),std::move(load),{});}
    std::int32_t append_staged(Name n,Loader allocate,Initializer initialize){
        if(!initialize)throw std::invalid_argument("empty staged initializer");
        return append_impl(std::move(n),std::move(allocate),std::move(initialize));
    }
private:
    std::int32_t append_impl(Name n,Loader load,Initializer initialize){
        check_mutation();if(sealed_&&!Dynamic)throw std::logic_error("sealed static resource list");if(!load)throw std::invalid_argument("empty loader");
        if(programmatic_.contains(n.programmatic)||human_.contains(n.human))throw std::invalid_argument("duplicate resource name");
        if(entries_.size()>=static_cast<std::size_t>(INT32_MAX))throw std::overflow_error("resource index exhausted");
        auto i=static_cast<std::int32_t>(entries_.size());auto e=std::make_unique<Entry>(Entry{std::move(n),0,{},std::move(load),std::move(initialize)});
        entries_.push_back(std::move(e));auto& name=slot(i).name;
        try{programmatic_.emplace(name.programmatic,i);human_.emplace(name.human,i);auto position=std::lower_bound(order_.begin(),order_.end(),i,[&](auto a,auto b){return before(a,b);});order_.insert(position,i);}
        catch(...){programmatic_.erase(name.programmatic);human_.erase(name.human);entries_.pop_back();throw;}
        return i;
    }
public:
    void erase(std::int32_t i) requires Dynamic {
        check_mutation();auto& e=live(i);if(e.count||e.loading)throw std::logic_error("resource still referenced or loading");if(e.object){if constexpr(Permanent)throw std::logic_error("permanent resource cannot be removed");else {catalog_detail::PurgingScope guard;destroy_group({i});}}
        programmatic_.erase(e.name.programmatic);human_.erase(e.name.human);order_.erase(std::find(order_.begin(),order_.end(),i));e.load={};e.initialize={};e.count=deleted_refcount;
    }
    void retain(std::int32_t i) override {catalog_detail::check_dependency(*this);auto& e=live(i);if(e.purging||purging_)throw std::logic_error("retain during purge");e.count=catalog_detail::increment_count(e.count);update_candidate(i);}
    void release(std::int32_t i) override {auto& e=live(i);e.count=catalog_detail::decrement_count(e.count);update_candidate(i);}
    T& get(std::int32_t i){return load_resource(i,false);}
    void preload(std::int32_t i) override{(void)get(i);}
    std::size_t purge() override {
        if constexpr(Permanent)return 0;
        catalog_detail::PurgingScope guard;PurgeScope scope(purging_);
        std::vector<std::int32_t> doomed;
        if constexpr(same_list_policy<Tag> ==SameList::prohibited){doomed.reserve(candidates_);for(auto i=candidate_head_;i>=0;i=slot(i).next)doomed.push_back(i);}
        else {
            // Only published residents have outgoing edges. Keep sparse trial
            // counts for residents and their targets, including unloaded targets,
            // rather than allocating arrays indexed by the catalog's extent.
            struct Trial {std::uint32_t count;std::vector<std::int32_t> edges;bool marked=false;};
            std::unordered_map<std::int32_t,Trial> trial;
            trial.reserve(candidates_);
            std::vector<std::int32_t> residents,work;
            residents.reserve(candidates_);
            for(auto i=candidate_head_;i>=0;i=slot(i).next){residents.push_back(i);trial.emplace(i,Trial{live(i).count,{}});}
            for(auto i:residents)edges_(*live(i).object,[&](auto d){
                if(!valid_id(d))throw std::logic_error("inconsistent same-list edge visitor");
                auto& target=trial.try_emplace(d,Trial{live(d).count,{}}).first->second;
                if(!target.count)throw std::logic_error("inconsistent same-list edge visitor");
                --target.count;trial.at(i).edges.push_back(d);
            });
            for(auto& [id,node]:trial)if(node.count){node.marked=true;work.push_back(id);}
            while(!work.empty()){auto i=work.back();work.pop_back();for(auto d:trial.at(i).edges){auto& node=trial.at(d);if(!node.marked){node.marked=true;work.push_back(d);}}}
            for(auto i:residents)if(!trial.at(i).marked)doomed.push_back(i);
        }
        destroy_group(doomed);return doomed.size();
    }
};
template<class T,class Tag,class Order=Asciibetical,bool Permanent=false> using StaticResourceList=BasicResourceList<T,Tag,false,Order,Permanent>;
template<class T,class Tag,class Order=Asciibetical,bool Permanent=false> using DynamicResourceList=BasicResourceList<T,Tag,true,Order,Permanent>;

namespace catalog_detail {
template<class... All,class... D> consteval bool known_dependencies(Dependencies<All...>,Dependencies<D...>){return (contains_dependency<D>(Dependencies<All...>{})&&...);}
template<class... T> struct UniqueTags;
template<> struct UniqueTags<>:std::true_type{};
template<class T,class... U> struct UniqueTags<T,U...>:std::bool_constant<(!(std::same_as<T,U>||...))&&UniqueTags<U...>::value>{};
template<class From,class... All> consteval auto row(Dependencies<All...>){return std::array<bool,sizeof...(All)>{contains_dependency<All>(typename From::dependencies{})...};}
template<class... Tags> consteval auto sort_tags(Dependencies<Tags...> all){
    constexpr auto n=sizeof...(Tags);static_assert((known_dependencies(all,typename Tags::dependencies{})&&...),"missing resource list prerequisite");
    std::array<std::array<bool,n>,n> edges{row<Tags>(all)...};std::array<std::size_t,n> order{};std::array<bool,n> done{};std::size_t k=0;
    for(;k<n;++k){std::size_t i=0;for(;i<n;++i){if(done[i])continue;bool ready=true;for(std::size_t j=0;j<n;++j)if(edges[i][j]&&!done[j])ready=false;if(ready)break;}if(i==n)break;done[i]=true;order[k]=i;}
    return std::pair{order,k};
}
}
template<class... Lists> class MasterResourceList : public CListBase {
    using Tags=Dependencies<typename Lists::tag...>;
    static_assert(catalog_detail::UniqueTags<typename Lists::tag...>::value,"duplicate resource list tag");
    static constexpr auto sorted=catalog_detail::sort_tags(Tags{});
    static_assert(sorted.second==sizeof...(Lists),"cyclic resource list dependency");
    std::array<CResourceList*,sizeof...(Lists)> order_;
    TypedType<CResourceList*> element_=value_type<CResourceList*>();
    void check(std::int32_t i)const{if(!valid_id(i))throw std::out_of_range("invalid master catalog index");}
public:
    explicit MasterResourceList(Lists&... lists):MasterResourceList(Name{"lorrs.resources","Resource Lists"},lists...){}
    explicit MasterResourceList(Name name,Lists&... lists):CListBase(std::move(name)){std::array<CResourceList*,sizeof...(Lists)> all{&lists...};for(std::size_t i=0;i<all.size();++i){for(std::size_t j=0;j<i;++j)if(all[i]->tag_type()==all[j]->tag_type())throw std::invalid_argument("duplicate resource list tag");order_[i]=all[sorted.first[i]];}}
    std::size_t size()const noexcept override{return order_.size();}
    bool valid_id(std::int32_t i)const noexcept override{return i>=0&&static_cast<std::size_t>(i)<size();}
    std::vector<std::int32_t> ids()const override{std::vector<std::int32_t> out;out.reserve(size());for(std::size_t i=0;i<size();++i)out.push_back(static_cast<std::int32_t>(i));return out;}
    const Name& item_name(std::int32_t i)const override{check(i);return order_[i]->name();}
    const void* item_address(std::int32_t i)const override{check(i);return &order_[i];}
    const CType& element_type()const noexcept override{return *element_;}
    std::int32_t find_id(std::string_view n,bool human=false)const override{for(auto i:ids()){auto& name=item_name(i);if((human?name.human:name.programmatic)==n)return i;}throw std::out_of_range("unknown master catalog entry");}
    const auto& order()const noexcept{return order_;}
    auto begin()const noexcept{return order_.begin();}auto end()const noexcept{return order_.end();}
    auto rbegin()const noexcept{return order_.rbegin();}auto rend()const noexcept{return order_.rend();}
    void preload_all(){for(auto list:order_)for(auto id:list->ordered_ids())list->preload(id);}
    std::size_t purge(){std::size_t n=0;for(auto i=rbegin();i!=rend();++i)n+=(*i)->purge();return n;}
};
template<class... L> MasterResourceList(Name,L&...)->MasterResourceList<L...>;
struct SetResourceResult{std::int32_t index;bool success;std::exception_ptr error;};
template<auto Accessor,bool Nullable=false,class OwnerTag=void> class ResourceIndex {
    using List=std::remove_reference_t<decltype(Accessor())>;
    static_assert(dependency_allowed<OwnerTag,typename List::tag>,"undeclared resource list dependency");
    std::int32_t index_=null_resource_index;
    static void retain(std::int32_t i){if(i==null_resource_index){if constexpr(!Nullable)throw std::invalid_argument("nonnullable resource index");}else Accessor().retain(i);}
    void release()noexcept{if(index_!=null_resource_index){try{Accessor().release(index_);}catch(...){std::terminate();}}}
    static inline thread_local std::vector<const ResourceIndex*> active_;
public:
    static constexpr bool nullable=Nullable;static constexpr auto accessor=Accessor;using tag=typename List::tag;
    ResourceIndex():ResourceIndex(Nullable?null_resource_index:0){}
    explicit ResourceIndex(std::int32_t i){retain(i);index_=i;}
    ResourceIndex(const ResourceIndex& other):ResourceIndex(other.index_){}
    ResourceIndex(ResourceIndex&& other)noexcept:index_(std::exchange(other.index_,null_resource_index)){}
    ~ResourceIndex(){release();}
    ResourceIndex& operator=(const ResourceIndex&)=delete;ResourceIndex& operator=(ResourceIndex&&)=delete;ResourceIndex& operator=(std::int32_t)=delete;
    std::int32_t index()const noexcept{return index_;}
    explicit operator bool()const noexcept{return index_!=null_resource_index;}
    const Name& name()const{return Accessor().item_name(index_);}
    decltype(auto) get()const{return Accessor().get(index_);}
    decltype(auto) operator*()const{return get();}auto operator->()const{return &get();}
    template<class Callback> SetResourceResult try_set(std::int32_t next,Callback&& callback)noexcept {
        auto old=index_;
        bool retained=false,entered=false;
        try{if(old==next){if(old==null_resource_index){if constexpr(!Nullable)throw std::invalid_argument("nonnullable resource index");}else if(!Accessor().valid_id(old)||!Accessor().count(old))throw std::logic_error("invalid old resource retention");return {old,true,{}};}
            if(std::find(active_.begin(),active_.end(),this)!=active_.end())throw std::logic_error("reentrant resource setter");
            active_.push_back(this);entered=true;
            if(old!=null_resource_index&&(!Accessor().valid_id(old)||!Accessor().count(old)))throw std::logic_error("invalid old resource retention");
            retain(next);retained=next!=null_resource_index;std::invoke(std::forward<Callback>(callback),std::as_const(*this),old,next);
            if(old!=null_resource_index)Accessor().release(old);
            index_=next;active_.pop_back();return {index_,true,{}};
        }catch(...){auto error=std::current_exception();if(retained){try{Accessor().release(next);}catch(...){std::terminate();}}if(entered)active_.pop_back();return {old,false,error};}
    }
    template<auto A,bool N,class O,class Callback> requires (A==Accessor)
    SetResourceResult try_set(const ResourceIndex<A,N,O>& next,Callback&& callback)noexcept{return try_set(next.index(),std::forward<Callback>(callback));}
};
inline std::int32_t require_resource_change(SetResourceResult result){if(!result.success)std::rethrow_exception(result.error);return result.index;}
}
// The same typed assignment machinery serves native and reflected writes.
#define LORRS_DETAIL_RESOURCE_SET(OWNER,MEMBER,VALUE) \
    ((OWNER)->MEMBER.try_set((VALUE),[lorrs_owner=(OWNER)]<class R>(const R& ref,std::int32_t old,std::int32_t next){ \
        [&]<class Owner>(Owner* owner){if constexpr(requires{owner->on_##MEMBER##_changing(ref,old,next);})owner->on_##MEMBER##_changing(ref,old,next);}(lorrs_owner); \
    }))
#define LORRS_TRY_SET_RESOURCE(MEMBER,VALUE) LORRS_DETAIL_RESOURCE_SET(this,MEMBER,VALUE)
#define LORRS_SET_RESOURCE(MEMBER,VALUE) (::lorrs::resources::require_resource_change(LORRS_TRY_SET_RESOURCE(MEMBER,VALUE)))

namespace lorrs::serialization {
template<auto A,bool N,class O,class F> struct Codec<resources::ResourceIndex<A,N,O>,F> {
    using Ref=resources::ResourceIndex<A,N,O>;
    static void write(std::ostream& s,const Ref& r,const Context& c){std::string n;if(r){auto& name=r.name();n=F::human_readable?name.human:name.programmatic;}else if constexpr(!N)throw Error("empty nonnullable resource reference");Codec<std::string,F>::write(s,n,c);}
    static Ref read(std::istream& s,const Context& c){auto n=Codec<std::string,F>::read(s,c);return Ref(n.empty()?resources::null_resource_index:A().find_id(n,F::human_readable));}
};
}
namespace lorrs::resources {
template<class Ref> class ResourceIndexType final:public NativeType<Ref>{
public:
    void visit_resource_references(const void* p,const ResourceReferenceVisitor& visit)const override{auto& r=*static_cast<const Ref*>(p);if(r)visit(Ref::accessor(),r.index());}
    TypeKind kind()const noexcept override{return TypeKind::list_item;}
    bool nullable()const noexcept override{return Ref::nullable;}
    const CListBase* target_list()const override{return &Ref::accessor();}
    void validate(const void* p)const override{auto i=static_cast<const Ref*>(p)->index();if(i==null_resource_index&&Ref::nullable)return;if(!Ref::accessor().valid_id(i))throw std::out_of_range("invalid resource reference");}
    std::int32_t list_index(const std::any& a)const override{auto& r=std::any_cast<const Ref&>(a);validate(&r);return r.index();}
    std::any list_value(std::int32_t i)const override{return Ref(i);}
    const void* dereference(const void* p)const override{auto& r=*static_cast<const Ref*>(p);validate(&r);return r?&r.get():nullptr;}
    // Nested collection values have no owning-property callback. Scalar native
    // members still require LORRS_RESOURCE_PROPERTY's owner-aware setter.
    void restore_value(void* p,const std::any& a)const override{auto& value=std::any_cast<const Ref&>(a);require_resource_change(static_cast<Ref*>(p)->try_set(value,[](auto&,auto,auto){}));}
    void assign_value(void* p,const std::any& a)const override{validate(&std::any_cast<const Ref&>(a));restore_value(p,a);}
    void read(std::istream& s,void* p,const serialization::Format& f,const serialization::Context& c)const override{assign_value(p,read_default(s,f,c));}
    std::any read_default(std::istream& s,const serialization::Format& f,const serialization::Context& c)const override{return serialization::read_dispatch<Ref>(static_cast<serialization::ConfiguredFormats*>(nullptr),f,s,c);}
    std::any read_value(std::istream& s,const void*,const serialization::Format& f,const serialization::Context& c)const override{return read_default(s,f,c);}
};
template<class Ref> TypedType<Ref> resource_index_type(){return make_type<ResourceIndexType<Ref>>();}
}
#define LORRS_RESOURCE_PROPERTY(MEMBER,HUMAN) \
    builder->add_managed_property(::lorrs::Name{#MEMBER,HUMAN}, &lorrs_self::MEMBER, \
        ::lorrs::resources::resource_index_type<decltype(lorrs_self::MEMBER)>(), \
        [](lorrs_self& owner,const auto& next){::lorrs::resources::require_resource_change(LORRS_DETAIL_RESOURCE_SET(&owner,MEMBER,next));})
