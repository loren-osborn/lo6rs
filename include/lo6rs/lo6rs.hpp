/** @file
 * @brief Convenience include for the dependency-free LO6RS core.
 *
 * Include a narrower header when a consumer needs only one subsystem. Optional
 * UI and scripting-engine adapters are deliberately not pulled in here.
 */
#pragma once
// Convenience header. Toolkit and JavaScript-engine adapters are opt-in.
#include <lo6rs/serialization.hpp>
#include <lo6rs/serialization/modes.hpp>
#include <lo6rs/event.hpp>
#include <lo6rs/runtime_class.hpp>
#include <lo6rs/bitfield.hpp>
#include <lo6rs/deprecated/image.hpp>
#include <lo6rs/geometry.hpp>
#include <lo6rs/color.hpp>
#include <lo6rs/point.hpp>
#include <lo6rs/reflected_geometry.hpp>
#include <lo6rs/polygon.hpp>
#include <lo6rs/cstring.hpp>
#include <lo6rs/graph.hpp>
#include <lo6rs/tree.hpp>
#include <lo6rs/lists.hpp>
#include <lo6rs/maps.hpp>
#include <lo6rs/catalogs.hpp>
#include <lo6rs/localization.hpp>
#include <lo6rs/editor.hpp>
#include <lo6rs/scripting.hpp>
