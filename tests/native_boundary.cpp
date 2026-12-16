#include <lo6rs/scripting/native_boundary.hpp>
#include <lo6rs/tree.hpp>
#include <ilcpl/native_objects.hpp>
#include <iostream>
#include <source_location>
using namespace lo6rs;
using namespace lo6rs::scripting;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
template <class F>
void rejects(F&& fn, std::source_location location = std::source_location::current()) {
    bool caught_bool = false;
    try {
        fn();
    } catch (const std::exception&) {
        caught_bool = true;
    }
    if (!caught_bool)
        throw std::runtime_error("expected rejection at line " + std::to_string(location.line()));
}
struct CBoundaryProbe : CObject {
    int m_count = 0;
    int advance(int n) {
        return m_count += n;
    }
    LO6RS_DECLARE_CLASS(CBoundaryProbe, CObject);
};
LO6RS_BEGIN_CLASS(CBoundaryProbe, "Boundary probe")
LO6RS_NATIVE_METHOD(advance, "Advance");
LO6RS_END_CLASS()

static void value_bridge() {
    CSession session;
    const auto number = to_native_boundary(session, 4.5);
    LO6RS_TEST_CHECK(std::get<long double>(std::get<ilcpl::CNumber>(number).m_storage) == 4.5L);
    LO6RS_TEST_CHECK(std::get<double>(from_native_boundary(session, number)) == 4.5);
    LO6RS_TEST_CHECK(std::holds_alternative<ilcpl::CNull>(to_native_boundary(session, {})));
    LO6RS_TEST_CHECK(
        std::holds_alternative<std::monostate>(from_native_boundary(session, ilcpl::CNull{})));
    LO6RS_TEST_CHECK(std::get<bool>(from_native_boundary(session, true)));
    const std::string text("a\0b", 3);
    LO6RS_TEST_CHECK(std::get<std::string>(
                         from_native_boundary(session, to_native_boundary(session, text))) == text);
    const ilcpl::CNumericPreference preference{ilcpl::NumericCategory::SIGNED_INTEGER, 64,
                                               ilcpl::type_id<long long>()};
    LO6RS_TEST_CHECK(std::get<double>(from_native_boundary(
                         session, ilcpl::CNumber{std::int64_t(-42), preference})) == -42);
    rejects([&] {
        from_native_boundary(session, ilcpl::CNumber{std::uint64_t(9007199254740992ULL), {}});
    });
    rejects([&] {
        from_native_boundary(session, ilcpl::CNumber{std::int64_t(-9007199254740992LL), {}});
    });
    rejects([&] {
        from_native_boundary(session,
                             ilcpl::CNumber{std::numeric_limits<long double>::infinity(), {}});
    });
    if constexpr (std::numeric_limits<long double>::digits > std::numeric_limits<double>::digits)
        rejects([&] {
            from_native_boundary(
                session, ilcpl::CNumber{1.0L + std::numeric_limits<long double>::epsilon(), {}});
        });
    rejects([&] { to_native_boundary(session, std::numeric_limits<double>::quiet_NaN()); });
    rejects([&] { to_native_boundary(session, Array{1.0}); });
    rejects([&] { to_native_boundary(session, CListToken{}); });
    rejects([&] { from_native_boundary(session, ilcpl::CCallableHandle{}); });
    rejects([&] {
        from_native_boundary(session,
                             ilcpl::CEnumerationValue{ilcpl::type_id<int>(), std::int64_t(1), {}});
    });
}

static void object_bridge() {
    CSession session;
    CBoundaryProbe actor;
    const auto token = session.bind(actor);
    const auto handle = std::get<ilcpl::CObjectHandle>(to_native_boundary(session, token));
    auto registry_ptr = session.nativeObjectRegistryOwner();
    LO6RS_TEST_CHECK(registry_ptr.get() == &session.nativeObjectRegistry());
    LO6RS_TEST_CHECK(registry_ptr->contains(handle));
    LO6RS_TEST_CHECK(std::get<CObjectToken>(from_native_boundary(session, handle)) == token);
    const auto readonly = std::get<CObjectToken>(from_native_boundary(session, handle.asConst()));
    LO6RS_TEST_CHECK(readonly != token && session.nativeHandle(readonly).isConst());
    LO6RS_TEST_CHECK(session.nativeHandle(readonly).id() == handle.id());
    rejects([&] { session.invoke(readonly, "advance", {1.0}); });
    ilcpl::CTypeCatalog catalog;
    const auto advance = ilcpl::CMethod::bind<&CBoundaryProbe::advance>(catalog);
    const ilcpl::BoundaryValue args[]{to_native_boundary(session, 2.0)};
    auto result = advance.invoke(*registry_ptr, handle, args);
    LO6RS_TEST_CHECK(result &&
                     std::get<double>(from_native_boundary(session, *result.m_value)) == 2);
    LO6RS_TEST_CHECK(actor.m_count == 2);
    CSession other;
    rejects([&] { from_native_boundary(other, handle); });
    auto unrelated = registry_ptr->make<int>(3);
    rejects([&] { from_native_boundary(session, unrelated); });
    // Even a foreign CObject handle must not become an unguarded script token.
    CBoundaryProbe never_exposed;
    auto unguarded = registry_ptr->borrow(never_exposed);
    rejects([&] { from_native_boundary(session, unguarded); });
    LO6RS_TEST_CHECK(registry_ptr->invalidate(unguarded));
    ilcpl::CObjectHandle expired;
    {
        CBoundaryProbe temporary;
        expired = session.nativeHandle(session.bind(temporary));
    }
    rejects([&] { from_native_boundary(session, expired); });
    CSession copied = session;
    LO6RS_TEST_CHECK(std::get<CObjectToken>(from_native_boundary(copied, handle)) == token);
    // A session copy can expose additional mutable views through the common
    // registry, but cannot change the original session's local access table.
    CSession readonly_session;
    const auto readonly_only = readonly_session.bind(std::as_const(actor));
    CSession mutable_session = readonly_session;
    const auto mutable_token = mutable_session.bind(actor);
    const auto mutable_handle = mutable_session.nativeHandle(mutable_token);
    LO6RS_TEST_CHECK(mutable_handle.id() == readonly_session.nativeHandle(readonly_only).id());
    LO6RS_TEST_CHECK(!mutable_handle.isConst());
    rejects([&] { readonly_session.nativeToken(mutable_handle); });
    LO6RS_TEST_CHECK(readonly_session.nativeToken(mutable_handle.asConst()) == readonly_only);
}

static void callable_bridge() {
    auto session_ptr = std::make_shared<CSession>();
    CBoundaryProbe actor;
    const auto token = session_ptr->bind(actor);
    int calls = 0;
    auto exported = export_native_callable(session_ptr, [&calls](const Array& args) -> CValue {
        if (args.size() != 1)
            throw std::invalid_argument("expected one token");
        ++calls;
        return args.front();
    });
    const ilcpl::BoundaryValue arguments[]{to_native_boundary(*session_ptr, token)};
    auto result = ilcpl::invoke_callable(exported, arguments);
    LO6RS_TEST_CHECK(result && std::get<ilcpl::CObjectHandle>(*result.m_value).id() ==
                                   session_ptr->nativeHandle(token).id());
    auto imported = import_native_callable(session_ptr, exported);
    const auto checked = try_invoke_native(*session_ptr, exported, {});
    LO6RS_TEST_CHECK(checked.encounteredError() &&
                     checked.getError()->code() == ErrorCode::NATIVE_INVOCATION_FAILED &&
                     checked.describeError().find("expected one token") != std::string::npos);
    const auto invalid_handle = try_invoke_native(*session_ptr, {}, {});
    LO6RS_TEST_CHECK(invalid_handle.encounteredError());
    LO6RS_TEST_CHECK(try_to_native_boundary(*session_ptr, CObjectToken{999}).encounteredError());
    LO6RS_TEST_CHECK(
        try_from_native_boundary(*session_ptr, ilcpl::CObjectHandle{}).encounteredError());
    LO6RS_TEST_CHECK(try_to_native_boundary(*session_ptr, Array{}).encounteredError());
    LO6RS_TEST_CHECK(try_invoke_native(*session_ptr, exported, {Array{}}).encounteredError());
    LO6RS_TEST_CHECK(std::get<CObjectToken>(imported({token})) == token);
    LO6RS_TEST_CHECK(ilcpl::invoke_callable(exported, {}).m_error ==
                     ilcpl::InvocationError::SCRIPT_EXCEPTION);
    const ilcpl::BoundaryValue invalid[]{ilcpl::CCallableHandle{}};
    auto bad_argument = ilcpl::invoke_callable(exported, invalid);
    LO6RS_TEST_CHECK(bad_argument.m_error == ilcpl::InvocationError::ARGUMENT_CONVERSION &&
                     bad_argument.m_argumentIndex == 0 && bad_argument.m_message);
    auto bad_result =
        export_native_callable(session_ptr, [](const Array&) -> CValue { return Array{1.0}; });
    LO6RS_TEST_CHECK(ilcpl::invoke_callable(bad_result, {}).m_error ==
                     ilcpl::InvocationError::RETURN_CONVERSION);
    rejects([&] { imported({CValue(Array{1.0})}); });
    rejects([&] { imported({}); });
    LO6RS_TEST_CHECK(calls == 2);
    rejects([&] { export_native_callable(session_ptr, {}); });
    rejects([&] { import_native_callable(session_ptr, {}); });
    auto void_callable = ilcpl::make_callable(
        [](std::span<const ilcpl::BoundaryValue>,
           std::pmr::memory_resource*) -> ilcpl::CInvocationResult { return {}; });
    LO6RS_TEST_CHECK(std::holds_alternative<std::monostate>(
        import_native_callable(session_ptr, void_callable)({})));
    const auto empty = try_invoke_native(*session_ptr, void_callable, {});
    LO6RS_TEST_CHECK(empty.hasValue() && std::holds_alternative<std::monostate>(empty.value()));
    session_ptr.reset();
    LO6RS_TEST_CHECK(ilcpl::invoke_callable(exported, arguments).m_error ==
                     ilcpl::InvocationError::INVALID_CALLABLE);
    rejects([&] { imported({token}); });
}

int main() {
    try {
        value_bridge();
        object_bridge();
        callable_bridge();
        std::cout << "ILCPL neutral boundary bridge: PASS\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
