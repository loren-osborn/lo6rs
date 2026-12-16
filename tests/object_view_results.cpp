#include <lo6rs/reflection/object_view.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>

using namespace lo6rs;
namespace {
struct CExample : CObject {
    const CClassInfo& GetClassInfo() const override {
        std::abort();
    }
    CExample() = default;
    explicit CExample(ReflectionAccess access) : CObject(access) {}
    static CExample definition() {
        return CExample(ReflectionAccess::DEFINITION);
    }
};
void check(bool condition, std::source_location loc = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "failed at %u\n", loc.line());
        std::abort();
    }
}
} // namespace
int main() {
    CObjectView empty, expired;
    check(empty.tryRead().encounteredError() && empty.tryGet().encounteredError());
    {
        CExample object;
        CObjectView view(object);
        const auto read = view.tryRead();
        const auto get = view.tryGet();
        check(read.hasValue() && get.hasValue() && read.value() == &object &&
              get.value() == &object);
        check(view.alive() && !view.readOnly());
        CObjectView constant(static_cast<const CExample&>(object));
        const auto const_read = constant.tryRead();
        check(const_read.hasValue() && const_read.value() == &object);
        check(constant.tryGet().getError()->code() == ErrorCode::UNSUPPORTED_PROPERTY_OPERATION);
        auto definition = CExample::definition();
        CObjectView def_view(definition);
        const auto def_read = def_view.tryRead();
        check(def_read.hasValue() && def_read.value() == &definition &&
              def_view.tryGet().encounteredError());
        expired = view;
    }
    CCallStackDebugContext ctx;
    CCallStackDebugContext::CFrame frame(ctx, {"inspect editor object"});
    auto result = expired.getImpl(ctx);
    check(result.encounteredError() &&
          result.getError()->code() == ErrorCode::INVALID_PROPERTY_STORAGE);
    check(result.describeError().find("inspect editor object") != std::string::npos);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)expired.getImpl(throwing);
    } catch (const CException& error) {
        caught = error.error().code() == ErrorCode::INVALID_PROPERTY_STORAGE;
    }
    check(caught);
#endif
#if LO6RS_HAS_EXCEPTIONS
    bool legacy = false;
    try {
        (void)expired.get();
    } catch (const std::runtime_error&) {
        legacy = true;
    }
    check(legacy);
#endif
}
