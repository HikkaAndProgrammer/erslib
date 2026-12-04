#pragma once

// std
#include <algorithm>
#include <cmath>
#include <concepts>
#include <limits>


namespace ers::impl::util {
    template<std::floating_point T>
    constexpr bool equals(
        T lhs, T rhs,
        T relative = std::numeric_limits<T>::epsilon() * 4,
        T absolute = std::numeric_limits<T>::min()
    ) {
        if (lhs == rhs)
            return true;

        const T diff = std::fabs(lhs - rhs);
        return diff <= absolute || diff <= relative * std::max(std::fabs(lhs), std::fabs(rhs));
    }


    template<typename T>
    constexpr int log10_ceil(T x) {
        return x < 10 ? 1 : 1 + log10_ceil(x / 10);
    }
}


// Exports ---------------------------------------------------------------------

namespace ers::util {
    using impl::util::equals;
    using impl::util::log10_ceil;
}
