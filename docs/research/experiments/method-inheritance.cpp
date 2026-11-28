// Research experiment, not an installed LO6RS API. No Boost dependency.
// Build: c++ -std=c++20 -Wall -Wextra -Wpedantic method-inheritance.cpp -o methods
#include <functional>
#include <iostream>
#include <stdexcept>
#include <type_traits>

#define CHECK(...) do { if (!(__VA_ARGS__)) throw std::runtime_error(#__VA_ARGS__); } while (false)
#define BASE_METHODS(X) \
    X(PURE, int, score, (int value), (value), const) \
    X(NATIVE, int, rest, (), (), const)
#define CHILD_METHODS(X) \
    X(NATIVE, int, score, (int value), (value), const) \
    X(PURE, int, move, (int distance), (distance), )
#define LEAF_METHODS(X) \
    X(NATIVE, int, move, (int distance), (distance), )
#define DECLARE_PURE(R, N, P, A, Q) virtual R N P Q = 0;
#define DECLARE_NATIVE(R, N, P, A, Q) virtual R N P Q;
#define DECLARE(K, R, N, P, A, Q) DECLARE_##K(R, N, P, A, Q)
struct Base {
    virtual ~Base() = default;
    BASE_METHODS(DECLARE)
};
int Base::rest() const { return 7; }
struct Child : Base { CHILD_METHODS(DECLARE) };
int Child::score(int value) const { return value + 10; }
struct Leaf : Child { LEAF_METHODS(DECLARE) };
int Leaf::move(int distance) { return distance * 2; }

// Engine-neutral toy dispatch. The real bridge uses typed RuntimeMethod.
struct Dispatch {
    std::function<int(int)> score_override, move_override;
    std::function<int()> rest_override;
};
template<class Native> struct RuntimeStorage : Native, Dispatch {};
#define RUNTIME_PURE(R, N, P, A, Q) \
    R N P Q override { \
        if (this->N##_override) return this->N##_override A; \
        throw std::logic_error("missing runtime implementation: " #N); \
    }
#define RUNTIME_NATIVE(R, N, P, A, Q) \
    R N P Q override { \
        if (this->N##_override) return this->N##_override A; \
        return Native::N A; \
    }
#define RUNTIME(K, R, N, P, A, Q) RUNTIME_##K(R, N, P, A, Q)
template<class Native, class Next> struct BaseRuntime : Next { BASE_METHODS(RUNTIME) };
template<class Native, class Next> struct ChildRuntime : Next { CHILD_METHODS(RUNTIME) };
template<class Native, class Next> struct LeafRuntime : Next { LEAF_METHODS(RUNTIME) };

// Compose layers from oldest native declaration to most derived. The
// original native class appears exactly once in the generated hierarchy.
using RuntimeBase = BaseRuntime<Base, RuntimeStorage<Base>>;
using RuntimeChild = ChildRuntime<Child, BaseRuntime<Child, RuntimeStorage<Child>>>;
using RuntimeLeaf = LeafRuntime<Leaf, ChildRuntime<Leaf, BaseRuntime<Leaf, RuntimeStorage<Leaf>>>>;

// For this unoverloaded-method experiment, a pointer-to-member type tells us
// whether the final native declaration still belongs to the original class.
// Skip a pure-method layer if a later native declaration supersedes it. A
// later PURE declaration supplies its own layer; a NATIVE one needs no stub.
template<class... T> void ignore_arguments(const T&...) noexcept {}
#define UNKNOWN_PURE(R, N, P, A, Q) \
    template<class Native, class Next, bool Same = \
        std::is_same_v<decltype(&Native::N), decltype(&Declaring::N)>> \
    struct UnknownImpl_##N : Next {}; \
    template<class Native, class Next> struct UnknownImpl_##N<Native, Next, true> : Next { \
        R N P Q override { ignore_arguments A; throw std::logic_error("unknown implementation: " #N); } \
    }; \
    template<class Native, class Next> using Unknown_##N = UnknownImpl_##N<Native, Next>;
#define UNKNOWN_NATIVE(R, N, P, A, Q) \
    template<class Native, class Next> struct Unknown_##N : Next {};
#define UNKNOWN(K, R, N, P, A, Q) UNKNOWN_##K(R, N, P, A, Q)
#define LAYER(K, R, N, P, A, Q) , Unknown_##N
// Compose a list of unary-on-Next method layers without Boost sequence helpers.
template<class Native, class Next, template<class, class> class... Layers>
struct Fold { using type = Next; };
template<class Native, class Next, template<class, class> class First,
         template<class, class> class... Rest>
struct Fold<Native, Next, First, Rest...> {
    using type = typename Fold<Native, First<Native, Next>, Rest...>::type;
};
namespace base_layers {
using Declaring = Base;
BASE_METHODS(UNKNOWN)
template<class Native, class Next>
using Apply = typename Fold<Native, Next BASE_METHODS(LAYER)>::type;
}
namespace child_layers {
using Declaring = Child;
CHILD_METHODS(UNKNOWN)
template<class Native, class Next>
using Apply = typename Fold<Native, Next CHILD_METHODS(LAYER)>::type;
}
namespace leaf_layers {
using Declaring = Leaf;
LEAF_METHODS(UNKNOWN)
template<class Native, class Next>
using Apply = typename Fold<Native, Next LEAF_METHODS(LAYER)>::type;
}
using UnknownBase = base_layers::Apply<Base, Base>;
using UnknownChild = child_layers::Apply<Child, base_layers::Apply<Child, Child>>;
using UnknownLeaf = leaf_layers::Apply<Leaf, child_layers::Apply<Leaf, base_layers::Apply<Leaf, Leaf>>>;
static_assert(std::is_abstract_v<Base> && std::is_abstract_v<Child>);
static_assert(!std::is_abstract_v<RuntimeBase> && !std::is_abstract_v<RuntimeChild>);
static_assert(!std::is_abstract_v<UnknownBase> && !std::is_abstract_v<UnknownChild>);
static_assert(!std::is_abstract_v<UnknownLeaf> && std::is_base_of_v<Leaf, RuntimeLeaf>);
template<class F> void rejects(F fn) {
    try { fn(); } catch (const std::logic_error&) { return; }
    throw std::runtime_error("missing implementation was not rejected");
}

int main() try {
    RuntimeLeaf leaf;
    Base& base = leaf;
    Child& child = leaf;
    CHECK(base.score(2) == 12 && base.rest() == 7 && child.move(3) == 6);
    leaf.score_override = [](int x) { return x * 3; };
    leaf.rest_override = [] { return 99; };
    leaf.move_override = [](int x) { return -x; };
    CHECK(base.score(2) == 6 && base.rest() == 99 && child.move(3) == -3);
    RuntimeBase runtime_base;
    rejects([&] { runtime_base.score(1); });
    runtime_base.score_override = [](int n) { return n + 5; };
    CHECK(runtime_base.score(1) == 6 && runtime_base.rest() == 7);
    RuntimeChild runtime_child;
    CHECK(runtime_child.score(1) == 11 && runtime_child.rest() == 7);
    rejects([&] { runtime_child.move(1); });
    UnknownBase unknown_base;
    CHECK(unknown_base.rest() == 7);
    rejects([&] { unknown_base.score(1); });
    UnknownChild unknown_child;
    CHECK(unknown_child.score(1) == 11 && unknown_child.rest() == 7);
    rejects([&] { unknown_child.move(1); });
    UnknownLeaf unknown_leaf;
    CHECK(unknown_leaf.score(1) == 11 && unknown_leaf.rest() == 7 && unknown_leaf.move(3) == 6);
    std::cout << "method inheritance experiment PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
