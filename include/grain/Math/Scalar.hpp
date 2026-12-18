#pragma once

#include <concepts>
#include <type_traits>

namespace Grain {

template<typename T>
concept ScalarType =
    std::is_arithmetic_v<T>;

} // namespace Grain