#pragma once

#ifndef ERSLIB_HAS_REFLECTION
#  error "erslib/core/meta/members requires C++26 static reflection (configure with ERSLIB_ENABLE_REFLECTION=ON)"
#endif


// std
#include <meta>
#include <string_view>
#include <vector>


// Details ---------------------------------------------------------------------

namespace ers::impl::meta {
    consteval bool has_attribute(std::meta::info target, std::meta::info attr) {
        return !std::meta::annotations_of_with_type(target, attr).empty();
    }


    consteval void collect_members(std::vector<std::meta::info>& out, std::meta::info type) {
        for (const auto base : std::meta::bases_of(type, std::meta::access_context::current()))
            collect_members(out, std::meta::type_of(base));

        for (const auto member : std::meta::nonstatic_data_members_of(type, std::meta::access_context::current()))
            out.push_back(member);
    }

    consteval std::vector<std::meta::info> members_of(std::meta::info type) {
        std::vector<std::meta::info> out;
        collect_members(out, type);
        return out;
    }
}


// Implementation --------------------------------------------------------------

namespace ers::impl::meta {
    template<typename T>
    inline constexpr auto members_v = std::define_static_array(members_of(^^T));

    template<std::meta::info M>
    using member_type_t = typename [:std::meta::dealias(std::meta::remove_cv(std::meta::type_of(M))):];

    template<std::meta::info M>
    inline constexpr std::string_view name_v = std::define_static_string(std::meta::identifier_of(M));

    template<typename T>
    inline constexpr std::string_view type_label_v = std::define_static_string(std::meta::display_string_of(^^T));
}
