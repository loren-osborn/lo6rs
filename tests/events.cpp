#include <lo6rs/event.hpp>
#include <lo6rs/lo6rs.hpp>
#include <iostream>
#include <type_traits>

using namespace lo6rs;

#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

struct CTestEvent : CEvent {
    explicit CTestEvent(int value) : m_value(value) {}
    int m_value;
};
struct CListener : CObject {
    int m_received = 0;
    void receiveEvent(const CEvent& event) override {
        if (const auto* test_ptr = dynamic_cast<const CTestEvent*>(&event))
            m_received += test_ptr->m_value;
    }
    LO6RS_DECLARE_CLASS(CListener, CObject);
};
LO6RS_BEGIN_CLASS(CListener, "Listener")
LO6RS_END_CLASS()
struct CPassive : CObject {
    LO6RS_DECLARE_CLASS(CPassive, CObject);
};
LO6RS_BEGIN_CLASS(CPassive, "Passive")
LO6RS_END_CLASS()

int main() {
    try {
        static_assert(std::derived_from<CObject, CEventListener>);
        static_assert(std::has_virtual_destructor_v<CEvent>);
        static_assert(std::has_virtual_destructor_v<CEventListener>);
        CEvent ignored;
        CTestEvent event(3);
        CEventListener listener;
        listener.receiveEvent(event);
        CPassive passive;
        static_cast<CObject&>(passive).receiveEvent(event);
        CListener object;
        CObject& base = object;
        base.receiveEvent(event);
        base.receiveEvent(ignored);
        LO6RS_TEST_CHECK(object.m_received == 3);
        LO6RS_TEST_CHECK(object.classInfo().parent() == &CObject::staticClassInfo());
        LO6RS_TEST_CHECK(object.classInfo().properties().empty());
        auto unknown_ptr = CListener::lo6rsMakeUnknown();
        unknown_ptr->receiveEvent(event);
        LO6RS_TEST_CHECK(static_cast<const CListener&>(*unknown_ptr).m_received == 3);
        auto definition_ptr = std::make_unique<CRuntimeDefinedClass>(
            CName{"RuntimeListener", "Runtime Listener"}, &CListener::staticClassInfo());
        const auto& definition = register_runtime_class(std::move(definition_ptr));
        auto runtime_ptr = definition.create();
        runtime_ptr->receiveEvent(event);
        LO6RS_TEST_CHECK(static_cast<const CListener&>(*runtime_ptr).m_received == 3);
        // The listener capability is native-only; receiving an event does not
        // create implicit reflected properties or change serialized bytes.
        std::ostringstream before, after;
        serialization::write_object(before, object, serialization::format<serialization::CText>());
        base.receiveEvent(event);
        serialization::write_object(after, object, serialization::format<serialization::CText>());
        LO6RS_TEST_CHECK(object.m_received == 6 && before.str() == after.str());
        std::cout << "Event listener tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
