/** @file
 * @brief Lightweight native event-listener contract.
 */
#pragma once

namespace lo6rs {
class CEvent;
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
