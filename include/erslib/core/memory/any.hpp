#pragma once

// std
#include <cstddef>
#include <cstring>
#include <memory>
#include <memory_resource>
#include <type_traits>
#include <utility>

// ers
#include <erslib/core/concept/sbo.hpp>
#include <erslib/core/exception.hpp>
#include <erslib/core/meta.hpp>
#include <erslib/core/type/maybe.hpp>


// Details ---------------------------------------------------------------------

namespace ers::impl {
    template<size_t Size, size_t Align>
    class TAny;


    template<typename T>
    inline constexpr bool is_in_place_type_v = false;

    template<typename T>
    inline constexpr bool is_in_place_type_v<std::in_place_type_t<T>> = true;
}

namespace ers::impl {
    template<size_t Size, size_t Align>
    struct TAnyStorage {
        union {
            void* heap;
            alignas(Align) std::byte buffer[Size];
        };
    };

    template<size_t Align>
    struct TAnyStorage<0, Align> {
        void* heap;
    };


    template<size_t Size, size_t Align>
    struct TAnyVtable {
        using target_type = TAny<Size, Align>;


        void (*destroy)(target_type& obj) noexcept;
        void (*dealloc)(target_type& obj) noexcept;
        void (*copy)(target_type& dst, const void* src);
        void (*move)(target_type& dst, target_type& src) noexcept;
        void (*change_resource)(target_type& obj, std::pmr::memory_resource* mr);


        template<typename T>
        static T* impl_alloc(target_type& obj) {
            if constexpr (!is_sbo_applicable_v<T, Size, Align>) {
                obj.m_storage.heap = obj.m_mr->allocate(sizeof(T), alignof(T));
                obj.m_policy = ESboPolicy::Dynamic;
                return static_cast<T*>(obj.m_storage.heap);
            } else {
                obj.m_policy = ESboPolicy::Embedded;
                return reinterpret_cast<T*>(obj.m_storage.buffer);
            }
        }

        template<typename T>
        static void impl_destroy(target_type& obj) noexcept {
            if constexpr (!std::is_trivially_destructible_v<T>)
                std::destroy_at(obj.template _data_as<T>());
        }

        template<typename T>
        static void impl_dealloc(target_type& obj) noexcept {
            if constexpr (!is_sbo_applicable_v<T, Size, Align>) {
                obj.m_mr->deallocate(obj.m_storage.heap, sizeof(T), alignof(T));
                obj.m_storage.heap = nullptr;
            }

            obj.m_policy = ESboPolicy::Empty;
        }

        template<typename T>
        static void impl_copy(target_type& dst, const void* src) {
            T* ptr = impl_alloc<T>(dst);

            try {
                std::construct_at(ptr, *static_cast<const T*>(src));
            } catch (...) {
                impl_dealloc<T>(dst);
                throw;
            }
        }

        template<typename T>
        static void impl_move(target_type& dst, target_type& src) noexcept {
            if constexpr (is_sbo_applicable_v<T, Size, Align>) {
                T* from = src.template _data_as<T>();
                std::construct_at(reinterpret_cast<T*>(dst.m_storage.buffer), std::move(*from));
                std::destroy_at(from);
            } else
                dst.m_storage.heap = std::exchange(src.m_storage.heap, nullptr);

            dst.m_policy = std::exchange(src.m_policy, ESboPolicy::Empty);
        }

        template<typename T>
        static void impl_change_resource(target_type& obj, std::pmr::memory_resource* mr) {
            if (*mr == *obj.m_mr)
                return;

            if constexpr (!is_sbo_applicable_v<T, Size, Align>) {
                void* old_heap = obj.m_storage.heap;
                void* new_heap = mr->allocate(sizeof(T), alignof(T));

                try {
                    std::construct_at(static_cast<T*>(new_heap), std::move(*static_cast<T*>(old_heap)));
                } catch (...) {
                    mr->deallocate(new_heap, sizeof(T), alignof(T));
                    throw;
                }

                std::destroy_at(static_cast<T*>(old_heap));
                obj.m_mr->deallocate(old_heap, sizeof(T), alignof(T));

                obj.m_storage.heap = new_heap;
            }

            obj.m_mr = mr;
        }

        template<typename T>
        static constexpr auto make() {
            TAnyVtable vtable;

            vtable.destroy = &impl_destroy<T>;
            vtable.dealloc = &impl_dealloc<T>;

            if constexpr (std::is_copy_constructible_v<T>)
                vtable.copy = &impl_copy<T>;
            else
                vtable.copy = nullptr;

            vtable.move = &impl_move<T>;
            vtable.change_resource = &impl_change_resource<T>;

            return vtable;
        }

        template<typename T>
        static constexpr const auto& get() {
            static constexpr auto instance = make<T>();
            return instance;
        }
    };
}


// Implementation --------------------------------------------------------------

namespace ers::impl {
    template<size_t Size, size_t Align>
    class TAny {
        using storage_type = TAnyStorage<Size, Align>;
        using vtable_type = TAnyVtable<Size, Align>;

        friend vtable_type;


    public:
        struct placeholder_t {};


        // Member functions

        TAny() noexcept :
            m_mr(nullptr),
            m_vtable(nullptr),
            m_type(meta::type_hash_v<placeholder_t>),
            m_policy(ESboPolicy::Empty),
            m_storage { .heap = nullptr } {
        }

        TAny(const TAny& other) :
            TAny() {
            _copy_from(other);
        }
        TAny& operator=(const TAny& other) {
            if (this != &other) {
                TAny copy(other);
                reset();
                _steal(copy);
            }

            return *this;
        }

        TAny(TAny&& other) noexcept :
            TAny() {
            _steal(other);
        }
        TAny& operator=(TAny&& other) noexcept {
            if (this != &other) {
                reset();
                _steal(other);
            }

            return *this;
        }

        template<typename T>
            requires (!std::same_as<std::remove_cvref_t<T>, TAny> && !is_in_place_type_v<std::remove_cvref_t<T>>)
        TAny(T&& v, std::pmr::memory_resource* provided_mr = std::pmr::get_default_resource()) :
            TAny() {
            emplace_with_resource<T>(provided_mr, std::forward<T>(v));
        }
        template<typename T>
            requires (!std::same_as<std::remove_cvref_t<T>, TAny> && !is_in_place_type_v<std::remove_cvref_t<T>>)
        TAny& operator=(T&& v) {
            emplace<T>(std::forward<T>(v));
            return *this;
        }

        template<typename T, typename... Args>
        explicit TAny(std::in_place_type_t<T>, Args&&... args) :
            TAny() {
            emplace<T>(std::forward<Args>(args)...);
        }
        template<typename T, typename... Args>
        explicit TAny(std::in_place_type_t<T>, std::pmr::memory_resource* provided_mr, Args&&... args) :
            TAny() {
            emplace_with_resource<T>(provided_mr, std::forward<Args>(args)...);
        }

        ~TAny() {
            reset();
        }


        // Modifiers

        void change_resource(std::pmr::memory_resource* provided_mr) {
            if (has_value())
                m_vtable->change_resource(*this, provided_mr);
            else
                m_mr = provided_mr;
        }

        void reset() noexcept {
            if (has_value()) {
                m_vtable->destroy(*this);
                m_vtable->dealloc(*this);
            }

            m_mr = nullptr;
            m_vtable = nullptr;
            m_type = meta::type_hash_v<placeholder_t>;
            m_policy = ESboPolicy::Empty;
        }

        template<typename T, typename... Args>
            requires std::is_constructible_v<std::decay_t<T>, Args...>
        std::decay_t<T>* emplace(Args&&... args) {
            return emplace_with_resource<T>(
                m_mr ? m_mr : std::pmr::get_default_resource(),
                std::forward<Args>(args)...
            );
        }

        // Like std::any::emplace: the old value is destroyed first, so "args" must not refer to it.
        template<typename T, typename... Args>
            requires std::is_constructible_v<std::decay_t<T>, Args...>
        std::decay_t<T>* emplace_with_resource(std::pmr::memory_resource* provided_mr, Args&&... args) {
            using U = std::decay_t<T>;

            reset();
            m_mr = provided_mr;

            U* ptr = vtable_type::template impl_alloc<U>(*this);

            try {
                std::construct_at(ptr, std::forward<Args>(args)...);
            } catch (...) {
                vtable_type::template impl_dealloc<U>(*this);
                m_mr = nullptr;
                throw;
            }

            m_vtable = &vtable_type::template get<U>();
            m_type = meta::type_hash_v<U>;

            return ptr;
        }


        // Observers

        [[nodiscard]]
        constexpr bool has_value() const noexcept { return m_policy != ESboPolicy::Empty; }

        template<typename T>
        [[nodiscard]]
        constexpr bool same_as() const noexcept { return m_type == meta::type_hash_v<T>; }

        [[nodiscard]]
        constexpr size_t type() const noexcept { return m_type; }

        [[nodiscard]]
        bool is_copyable() const noexcept { return m_vtable && m_vtable->copy; }


        // Accessors

        // Unchecked: the stored type must be T.
        template<typename T>
        [[nodiscard]]
        T& get() { return *_data_as<T>(); }
        template<typename T>
        [[nodiscard]]
        const T& get() const { return *_data_as<T>(); }

        template<typename T>
        [[nodiscard]]
        T* get_if() noexcept { return same_as<T>() ? _data_as<T>() : nullptr; }
        template<typename T>
        [[nodiscard]]
        const T* get_if() const noexcept { return same_as<T>() ? _data_as<T>() : nullptr; }

        template<typename T>
        [[nodiscard]]
        maybe<T&> try_get() noexcept {
            if (auto* ptr = get_if<T>())
                return *ptr;
            return none;
        }
        template<typename T>
        [[nodiscard]]
        maybe<const T&> try_get() const noexcept {
            if (auto* ptr = get_if<T>())
                return *ptr;
            return none;
        }


        // Generators

        template<typename T, typename... Args>
        static TAny make(Args&&... args) {
            return TAny(std::in_place_type<T>, std::forward<Args>(args)...);
        }

        template<typename T, typename... Args>
        static TAny make_with_resource(std::pmr::memory_resource* provided_mr, Args&&... args) {
            return TAny(std::in_place_type<T>, provided_mr, std::forward<Args>(args)...);
        }


    protected:
        std::pmr::memory_resource* m_mr;
        const vtable_type* m_vtable;
        size_t m_type;
        ESboPolicy m_policy;
        storage_type m_storage;


    private:
        // Modifiers

        // Both expect "*this" to be empty.

        void _copy_from(const TAny& other) {
            if (!other.has_value())
                return;

            if (!other.m_vtable->copy)
                throw make_logic_error("ers::TAny: the stored type is not copyable");

            m_mr = other.m_mr;

            try {
                other.m_vtable->copy(*this, other._data());
            } catch (...) {
                m_mr = nullptr;
                throw;
            }

            m_vtable = other.m_vtable;
            m_type = other.m_type;
        }

        void _steal(TAny& other) noexcept {
            if (!other.has_value())
                return;

            m_mr = std::exchange(other.m_mr, nullptr);
            m_vtable = std::exchange(other.m_vtable, nullptr);
            m_type = std::exchange(other.m_type, meta::type_hash_v<placeholder_t>);

            m_vtable->move(*this, other);
        }


        // Accessors

        [[nodiscard]]
        const void* _data() const noexcept {
            switch (m_policy) {
                case ESboPolicy::Dynamic:
                    return m_storage.heap;

                case ESboPolicy::Embedded:
                    return m_storage.buffer;

                default:
                    return nullptr;
            }
        }

        template<typename T>
        [[nodiscard]]
        T* _data_as() noexcept {
            if constexpr (is_sbo_applicable_v<T, Size, Align>)
                return reinterpret_cast<T*>(m_storage.buffer);
            else
                return static_cast<T*>(m_storage.heap);
        }
        template<typename T>
        [[nodiscard]]
        const T* _data_as() const noexcept {
            if constexpr (is_sbo_applicable_v<T, Size, Align>)
                return reinterpret_cast<const T*>(m_storage.buffer);
            else
                return static_cast<const T*>(m_storage.heap);
        }
    };
}


// General use-case

namespace ers::impl {
    using Any = TAny<32, alignof(std::max_align_t)>;
}
