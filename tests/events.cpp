#include <lo6rs/event.hpp>
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <type_traits>

using namespace lo6rs;

#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

struct CTestEvent : CEvent {
    CTestEvent() = default;
    explicit CTestEvent(int value) : m_value(value) {}
    int m_value = 0;
    CEvent* m_pNext = nullptr;
    LO6RS_DECLARE_CLASS(CTestEvent, CEvent);
};
LO6RS_BEGIN_CLASS(CTestEvent, "Test Event")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_pNext, "next", "Next", object_pointer_type<CEvent>());
LO6RS_END_CLASS()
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
        static_assert(std::derived_from<CEvent, CObject>);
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
        // Registration transfers ownership to the permanent registry. Retain its
        // descriptor address rather than binding a reference to the transfer call.
        const auto* registered_ptr = &register_runtime_class(std::move(definition_ptr));
        auto runtime_ptr = registered_ptr->create();
        LO6RS_TEST_CHECK(&runtime_ptr->classInfo() == registered_ptr);
        runtime_ptr->receiveEvent(event);
        LO6RS_TEST_CHECK(static_cast<const CListener&>(*runtime_ptr).m_received == 3);
        // The listener capability is native-only; receiving an event does not
        // create implicit reflected properties or change serialized bytes.
        std::ostringstream before, after;
        serialization::write_object(before, object, serialization::format<serialization::CText>());
        base.receiveEvent(event);
        serialization::write_object(after, object, serialization::format<serialization::CText>());
        LO6RS_TEST_CHECK(object.m_received == 6 && before.str() == after.str());
        LO6RS_TEST_CHECK(event.classInfo().parent() == &CEvent::staticClassInfo());
        LO6RS_TEST_CHECK(CEvent::staticClassInfo().parent() == &CObject::staticClassInfo());
        LO6RS_TEST_CHECK(CEvent::staticClassInfo().properties().empty());
        event.m_pNext = &event;
        for (const auto* format_ptr : {&serialization::default_stream_text(),
                                       &serialization::default_stream_binary(),
                                       &serialization::default_stream_wire()}) {
            std::stringstream bytes;
            format_ptr->writeGraph(bytes, event);
            auto graph = format_ptr->readGraphStrict(bytes);
            auto& restored = dynamic_cast<CTestEvent&>(graph.root());
            LO6RS_TEST_CHECK(restored.m_value == 3 && restored.m_pNext == &restored);
            CListener recipient;
            LO6RS_TEST_CHECK(recipient.m_received == 0);
            recipient.receiveEvent(restored);
            LO6RS_TEST_CHECK(recipient.m_received == 3);
        }
        auto unknown_event_ptr = CEvent::lo6rsMakeUnknown();
        LO6RS_TEST_CHECK(dynamic_cast<CEvent*>(unknown_event_ptr.get()) != nullptr);
        std::cout << "Event listener tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
