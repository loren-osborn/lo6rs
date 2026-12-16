#include <lo6rs/lists/item_type.hpp>
#include <lo6rs/reflection/sequence.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
struct Tag {};
using List = CList<int, Tag>;
using Index = CListIndex<Tag>;
using ContextIndex = CContextListIndex<Tag>;
List& catalog() {
    static List list({"numbers", "Numbers"}, integer_type<int>());
    return list;
}
void check(bool value, std::source_location location = std::source_location::current()) {
    if (!value) {
        std::fprintf(stderr, "failed at %u\n", location.line());
        std::abort();
    }
}
} // namespace
int main() {
    auto& list = catalog();
    auto a = list.insert({"a", "Alpha"}, 1);
    auto b = list.insert({"b", "Beta"}, 2);
    auto deleted = list.insert({"removed", "Removed"}, 3);
    list.erase(deleted);
    CCallStackDebugContext ctx;
    const auto& erased = static_cast<const CListBase&>(list);
    auto named = erased.itemNameImpl(a.value(), ctx);
    check(named.hasValue() && named.value()->m_human == "Alpha");
    auto found = erased.findIdImpl("Beta", true, ctx);
    check(found.hasValue() && found.value() == b.value());
    check(erased.itemNameImpl(deleted.value(), ctx).encounteredError());
    check(erased.findIdImpl("removed", false, ctx).encounteredError());
    auto type = list_item_type(&catalog, false);
    auto nullable = list_item_type(&catalog, true);
    auto contextual = contextual_list_item_type(&catalog, true);
    check(type->supportsResultValueOperations());
    check(type->validateBoxedImpl(memory::any(a), ctx).hasValue());
    check(type->validateBoxedImpl(memory::any(7), ctx).getError()->code() ==
          ErrorCode::INVALID_BOXED_PROPERTY_TYPE);
    check(type->validateImpl(&deleted, ctx).getError()->code() ==
          ErrorCode::PROPERTY_RANGE_VIOLATION);
    check(type->defaultValueImpl(ctx).encounteredError() &&
          nullable->defaultValueImpl(ctx).hasValue());
    Index dest = a;
    check(type->assignValueImpl(&dest, memory::any(b), ctx).hasValue() && dest == b);
    check(type->assignValueImpl(&dest, memory::any(deleted), ctx).encounteredError() && dest == b);
    auto foreign = std::make_shared<CList<double>>(
        CName{"foreign", "Foreign"}, value_type<double>(), true, ListRegistration::CONTEXT_LOCAL);
    ContextIndex incompatible{0, foreign};
    check(contextual->validateImpl(&incompatible, ctx).getError()->code() ==
          ErrorCode::INVALID_PROPERTY_STORAGE);
    auto local = std::make_shared<List>(CName{"numbers", "Numbers"}, integer_type<int>(), true,
                                        ListRegistration::CONTEXT_LOCAL);
    auto local_b = local->insert({"b", "Beta"}, 20);
    auto local_a = local->insert({"a", "Alpha"}, 10);
    CContext global_context, local_context;
    local_context.knowledge().m_pAssetContext = std::make_shared<CAssetContext>();
    check(local_context.knowledge().m_pAssetContext->tryBindCatalog(local).hasValue());
    for (auto f : formats()) {
        check(type->supportsResultIO(*f, global_context));
        std::ostringstream bytes, expected;
        check(type->writeImpl(bytes, &a, *f, global_context, ctx).hasValue());
        const auto& name = list.itemName(a.value());
        std::string encoded_name(f->m_bHumanReadable ? name.m_human : name.m_programmatic);
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), *f, expected, encoded_name,
                       global_context);
        check(bytes.str() == expected.str());
        std::istringstream in(bytes.str());
        dest = b;
        check(type->readImpl(in, &dest, *f, global_context, ctx).hasValue() && dest == a);
        std::istringstream truncated(bytes.str().substr(0, bytes.str().size() - 1));
        check(type->readImpl(truncated, &dest, *f, global_context, ctx).encounteredError() &&
              dest == a);
        std::ostringstream unknown;
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), *f, unknown,
                       std::string("missing"), global_context);
        std::istringstream invalid(unknown.str());
        check(type->readImpl(invalid, &dest, *f, global_context, ctx).encounteredError() &&
              dest == a);
        std::istringstream contextual_in(bytes.str());
        ContextIndex next{local_b.value(), local};
        check(contextual->readImpl(contextual_in, &next, *f, local_context, ctx).hasValue());
        check(next.value() == local_a.value() && next.owner() == local);
        std::ostringstream local_bytes;
        check(contextual->writeImpl(local_bytes, &next, *f, local_context, ctx).hasValue() &&
              local_bytes.str() == bytes.str());
        std::istringstream compact_in(bytes.str());
        check(type->readImpl(compact_in, &dest, *f, local_context, ctx).encounteredError() &&
              dest == a);
        auto nested = sequence_type<Index>(nullable);
        std::vector<Index> values{a, Index{}, b};
        std::stringstream nested_bytes;
        check(nested->writeImpl(nested_bytes, &values, *f, global_context, ctx).hasValue());
        std::vector<Index> next_values;
        check(nested->readImpl(nested_bytes, &next_values, *f, global_context, ctx).hasValue() &&
              next_values == values);
    }
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)type->validateImpl(&deleted, throwing);
    } catch (const CException& e) {
        caught = e.error().code() == ErrorCode::PROPERTY_RANGE_VIOLATION;
    }
    check(caught);
#endif
}
