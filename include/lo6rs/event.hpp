/** @file
 * @brief Minimal native event and event-listener contracts.
 */
#pragma once

namespace lo6rs {
/// Application-defined events may derive from this polymorphic base.
class CEvent {
public:
    virtual ~CEvent() = default;
};

/** A native recipient of arbitrary application events.
 * Delivery is synchronous and explicitly initiated by the caller. The event
 * is borrowed for the duration of the call; the default implementation ignores
 * it. No registration, routing, ownership or reflection policy is implied.
 */
class CEventListener {
public:
    virtual ~CEventListener() = default;
    virtual void receiveEvent(const CEvent&) {}
};
} // namespace lo6rs
