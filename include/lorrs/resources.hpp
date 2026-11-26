#pragma once
#include <lorrs/lists.hpp>
#include <atomic>
#include <cassert>
namespace lorrs::resources {
struct ResourceId { std::uint64_t domain{}; std::size_t slot{}; bool operator==(const ResourceId&) const=default; };
struct ResourceInfo {
    ResourceId id;Name name;std::type_index type;std::size_t bytes,retain_count,external_count;
    bool resident,queued;std::vector<ResourceId> dependencies;
};
template<class T> class ResourceHandle {
    ResourceId id_;
    explicit ResourceHandle(ResourceId i):id_(i){}
    friend class ResourceManager;
public:
    ResourceId id() const noexcept { return id_; }
};
namespace detail {
inline constexpr std::size_t none=std::numeric_limits<std::size_t>::max();
inline std::uint64_t next_domain() { static std::atomic<std::uint64_t> v{1}; return v.fetch_add(1,std::memory_order_relaxed); }
struct Node {
    Name name; std::type_index type; std::size_t bytes;
    std::function<std::shared_ptr<void>()> load; std::vector<std::size_t> deps;
    std::shared_ptr<void> payload; std::size_t count{}; bool loading{};
    std::size_t prev=none,next=none; bool queued{};
    Node(Name n,std::type_index t,std::size_t b,std::function<std::shared_ptr<void>()> fn,std::vector<std::size_t> d):name(std::move(n)),type(t),bytes(b),load(std::move(fn)),deps(std::move(d)){}
};
struct State {
    const std::uint64_t domain=next_domain(); memory::Vector<memory::UniquePtr<Node>> nodes;
    std::size_t head=none,tail=none,bytes{}; bool mutating{};
    ~State() { for(auto i=nodes.rbegin();i!=nodes.rend();++i) (*i)->payload.reset(); }
    Node& node(ResourceId id) const { if(id.domain!=domain||id.slot>=nodes.size()) throw std::out_of_range("invalid resource identity"); return *nodes[id.slot]; }
    void unqueue(std::size_t i) noexcept { auto& n=*nodes[i]; if(!n.queued)return; if(n.prev!=none)nodes[n.prev]->next=n.next;else head=n.next; if(n.next!=none)nodes[n.next]->prev=n.prev;else tail=n.prev; n.prev=n.next=none;n.queued=false; }
    void queue(std::size_t i) noexcept { auto& n=*nodes[i]; if(n.queued)return; n.prev=tail;n.next=none;n.queued=true;if(tail!=none)nodes[tail]->next=i;else head=i;tail=i; }
    void release(std::size_t i) noexcept { auto& n=*nodes[i]; assert(n.count); if(--n.count==0&&n.payload)queue(i); }
    struct Guard { bool& flag; explicit Guard(bool& f):flag(f){if(flag)throw std::logic_error("reentrant resource operation");flag=true;} ~Guard(){flag=false;} };
    void acquire(std::size_t root) {
        Guard guard(mutating); struct Frame{std::size_t id,next;};
        memory::Vector<Frame> work; memory::Vector<std::size_t> increments,started,loaded;
        auto enter=[&](std::size_t i){ auto& n=*nodes[i]; if(n.count==std::numeric_limits<std::size_t>::max())throw std::overflow_error("retention overflow"); increments.push_back(i); ++n.count; unqueue(i); if(n.payload)return; if(n.loading)throw std::logic_error("resource dependency cycle"); started.push_back(i);n.loading=true;work.push_back({i,0}); };
        try {
            enter(root);
            while(!work.empty()) { auto& frame=work.back(); auto i=frame.id;auto& n=*nodes[i]; if(frame.next<n.deps.size()){auto d=n.deps[frame.next++];enter(d);continue;}
                if(n.bytes>std::numeric_limits<std::size_t>::max()-bytes)throw std::overflow_error("resident byte overflow");
                loaded.push_back(i); auto payload=n.load();if(!payload)throw std::runtime_error("resource loader returned null");n.payload=std::move(payload);bytes+=n.bytes;n.loading=false;work.pop_back();
            }
        } catch(...) {
            // Reverse construction order: dependent payloads die before dependencies.
            for(auto i=loaded.rbegin();i!=loaded.rend();++i){auto& n=*nodes[*i];if(n.payload){n.payload.reset();bytes-=n.bytes;}}
            for(auto i:started)nodes[i]->loading=false;
            for(auto i=increments.rbegin();i!=increments.rend();++i)release(*i);
            throw;
        }
    }
    bool evict_one() {
        Guard guard(mutating); if(head==none)return false; auto i=head;auto& n=*nodes[i];unqueue(i);assert(n.count==0&&n.payload);
        n.payload.reset();bytes-=n.bytes;for(auto dep:n.deps)release(dep);return true;
    }
};
}
template<class T> class Lease {
    std::shared_ptr<detail::State> state_; ResourceId id_{};
    Lease(std::shared_ptr<detail::State> state,ResourceId id):state_(std::move(state)),id_(id){}
    friend class ResourceManager;
public:
    Lease()=default; Lease(const Lease&)=delete; Lease& operator=(const Lease&)=delete;
    Lease(Lease&& r) noexcept:state_(std::move(r.state_)),id_(r.id_){}
    Lease& operator=(Lease&& r) noexcept { if(this!=&r){reset();state_=std::move(r.state_);id_=r.id_;}return *this; }
    ~Lease(){reset();}
    void reset() noexcept { if(state_){state_->release(id_.slot);state_.reset();} }
    explicit operator bool() const noexcept { return bool(state_); }
    T& get() const { if(!state_)throw std::logic_error("empty resource lease");return *static_cast<T*>(state_->node(id_).payload.get()); }
    T& operator*() const {return get();} T* operator->() const {return &get();}
};
template<class T,class Tag> class ResourceCatalog;
class ResourceManager {
    template<class T,class Tag> friend class ResourceCatalog;
    std::shared_ptr<detail::State> state_=memory::make_shared<detail::State>();
    void rollback_add(ResourceId id) noexcept { assert(id.domain==state_->domain&&id.slot+1==state_->nodes.size()); auto& n=*state_->nodes.back();assert(!n.payload&&!n.count);state_->nodes.pop_back(); }
public:
    ResourceManager()=default; ResourceManager(const ResourceManager&)=delete;ResourceManager& operator=(const ResourceManager&)=delete;
    template<class T,class Loader> requires std::invocable<Loader&> && std::same_as<std::invoke_result_t<Loader&>,std::unique_ptr<T>>
    ResourceHandle<T> add(Name n,std::size_t bytes,Loader loader,std::vector<ResourceId> dependencies={}) {
        detail::State::Guard guard(state_->mutating); std::vector<std::size_t> deps;
        for(auto& p:state_->nodes)if(p->name.programmatic==n.programmatic||p->name.human==n.human)throw std::invalid_argument("duplicate resource name");
        for(auto d:dependencies){(void)state_->node(d);if(std::find(deps.begin(),deps.end(),d.slot)==deps.end())deps.push_back(d.slot);}
        auto id=ResourceId{state_->domain,state_->nodes.size()};auto fn=[f=std::move(loader)]()mutable->std::shared_ptr<void>{return memory::share(f());};
        state_->nodes.push_back(memory::make_unique<detail::Node>(std::move(n),typeid(T),bytes,std::move(fn),std::move(deps)));return ResourceHandle<T>{id};
    }
    template<class T> Lease<T> acquire(ResourceHandle<T> h) { auto id=h.id();auto& n=state_->node(id);if(n.type!=typeid(T))throw std::invalid_argument("resource type mismatch");state_->acquire(id.slot);return Lease<T>{state_,id}; }
    std::size_t count(ResourceId id) const {return state_->node(id).count;}
    bool resident(ResourceId id) const {return bool(state_->node(id).payload);}
    const Name& name(ResourceId id) const {return state_->node(id).name;}
    // O(V+E) diagnostic snapshot; it never loads or retains a resource.
    std::vector<ResourceInfo> snapshot() const {
        if(state_->mutating)throw std::logic_error("resource snapshot during mutation");
        std::vector<ResourceInfo> result;result.reserve(state_->nodes.size());
        for(std::size_t i=0;i<state_->nodes.size();++i){auto& n=*state_->nodes[i];std::vector<ResourceId> deps;for(auto d:n.deps)deps.push_back({state_->domain,d});result.push_back({{state_->domain,i},n.name,n.type,n.bytes,n.count,n.count,bool(n.payload),n.queued,std::move(deps)});}
        for(auto& n:result)if(n.resident)for(auto d:n.dependencies){auto& dependency=result[d.slot];if(!dependency.external_count)throw std::logic_error("inconsistent resource count");--dependency.external_count;}
        return result;
    }
    std::size_t resident_bytes() const noexcept {return state_->bytes;}
    bool evict_one(){return state_->evict_one();}
    std::size_t evict_until(std::size_t budget){std::size_t n=0;while(resident_bytes()>budget&&evict_one())++n;return n;}
    std::size_t drain(){std::size_t n=0;while(evict_one())++n;return n;}
};
// Named catalog entries remain present when payloads are evicted. A property
// can use list_item_type() with an accessor returning list(), while a native
// user explicitly acquires a lease through this catalog.
template<class T,class Tag=T> class ResourceCatalog {
    ResourceManager& manager_; CList<ResourceHandle<T>,Tag> list_;
public:
    using Index=ListIndex<Tag>;
    ResourceCatalog(ResourceManager& manager,Name name):manager_(manager),list_(std::move(name),value_type<ResourceHandle<T>>(),false){}
    CList<ResourceHandle<T>,Tag>& list() noexcept {return list_;}
    const CList<ResourceHandle<T>,Tag>& list() const noexcept {return list_;}
    const ResourceHandle<T>& handle(Index i) const {return list_.at(i);}
    template<class Loader> Index add(Name name,std::size_t bytes,Loader loader,std::vector<ResourceId> dependencies={}) {
        Name qualified{list_.name().programmatic+"::"+name.programmatic,list_.name().human+" / "+name.human};
        auto h=manager_.add<T>(std::move(qualified),bytes,std::move(loader),std::move(dependencies));
        try {return list_.insert(std::move(name),h);}catch(...){manager_.rollback_add(h.id());throw;}
    }
    Lease<T> acquire(Index i){return manager_.acquire(handle(i));}
};
} // namespace lorrs::resources
