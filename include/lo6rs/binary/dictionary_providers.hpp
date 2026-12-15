/** @file
 * @brief External ordered dictionary provider contracts, independent of document plans.
 */
#pragma once
#include <lo6rs/binary/layouts.hpp>
#include <lo6rs/formats/context.hpp>

namespace lo6rs::serialization {
using CExternalStringDictionaryProvider =
    std::function<std::optional<memory::Vector<std::string>>(const CContext&)>;
using CExternalClassDictionaryProvider =
    std::function<std::optional<memory::Vector<CBinaryClassLayout>>(const CContext&)>;
} // namespace lo6rs::serialization
