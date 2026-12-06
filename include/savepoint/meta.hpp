#pragma once

#include <savepoint/entity.hpp>
#include <savepoint/fwd.hpp>
#include <savepoint/polymorph.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <limits>
#ifdef SAVEPOINT_REFLECTION
#include <meta>
#endif
#include <memory>
#include <optional>
#include <ostream>
#include <ranges>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

/** @cond INTERNAL */

// https://stackoverflow.com/questions/4384765/whats-the-difference-between-pretty-function-function-func
template<typename T>
[[nodiscard]] static constexpr std::string_view SavepointFunctionName()
{
#if defined(_MSC_VER)
    return __FUNCSIG__;
#elif defined(__clang__) || defined(__GNUC__)
    return __PRETTY_FUNCTION__;
#else
    return {};
#endif
}

static constexpr size_t kSavepointNamePrefix = SavepointFunctionName<void>().find("void");
static constexpr size_t kSavepointNameSuffix = SavepointFunctionName<void>().size() - kSavepointNamePrefix - 4;

// Try to extract the type name from the function signature
template<typename T>
[[nodiscard]] static constexpr std::string_view SavepointTypeNameOf()
{
    std::string_view name = SavepointFunctionName<T>();
    if (name.empty())
    {
        return {};
    }
    name = name.substr(kSavepointNamePrefix, name.size() - kSavepointNamePrefix - kSavepointNameSuffix);
    for (std::string_view prefix : {"class ", "struct ", "enum ", "union "})
    {
        if (name.starts_with(prefix))
        {
            name.remove_prefix(prefix.size());
            break;
        }
    }
    return name;
}

// std::unique_ptr
template<typename T>
struct SavepointIsUniquePointerImpl : std::false_type {};
template<typename T, typename Deleter>
struct SavepointIsUniquePointerImpl<std::unique_ptr<T, Deleter>> : std::true_type {};
template<typename T>
concept SavepointIsUniquePointer = SavepointIsUniquePointerImpl<T>::value;

// std::shared_ptr
template<typename T>
void Visit(SavepointVisitor& visitor, std::shared_ptr<T>& item)
{
    static_assert(sizeof(T) == 0, "std::shared_ptr is unsupported");
}

// std::unique_ptr
template<typename T>
concept SavepointIsStdPointer = SavepointIsUniquePointer<T>;
template<SavepointIsStdPointer T>
void Visit(SavepointVisitor& visitor, T& item);

template<typename T>
concept SavepointIsPointer = std::is_pointer_v<T> || SavepointIsStdPointer<T>;

template<typename T, typename Polymorph>
concept SavepointIsPolymorphPointer = SavepointIsStdPointer<T> && std::is_base_of_v<Polymorph, typename T::element_type>;

// std::tuple
template<typename T>
struct SavepointIsTupleImpl : std::false_type {};
template<typename First, typename Second>
struct SavepointIsTupleImpl<std::pair<First, Second>> : std::true_type {};
template<typename... Args>
struct SavepointIsTupleImpl<std::tuple<Args...>> : std::true_type {};
template<typename T>
concept SavepointIsTuple = SavepointIsTupleImpl<T>::value;
template<SavepointIsTuple T>
void Visit(SavepointVisitor& visitor, T& item);

// std::optional
template<typename T>
struct SavepointIsOptionalImpl : std::false_type {};
template<typename T>
struct SavepointIsOptionalImpl<std::optional<T>> : std::true_type {};
template<typename T>
concept SavepointIsOptional = SavepointIsOptionalImpl<T>::value;
template<SavepointIsOptional T>
void Visit(SavepointVisitor& visitor, T& item);

// std::variant
template<typename T>
struct SavepointIsVariantImpl : std::false_type {};
template<typename... Args>
struct SavepointIsVariantImpl<std::variant<Args...>> : std::true_type {};
template<typename T>
concept SavepointIsVariant = SavepointIsVariantImpl<T>::value;
template<SavepointIsVariant T>
void Visit(SavepointVisitor& visitor, T& item);

// std::monostate
inline void Visit(SavepointVisitor& visitor, std::monostate& item);

// std::chrono::duration
template<typename T>
struct SavepointIsDurationImpl : std::false_type {};
template<typename Rep, typename Period>
struct SavepointIsDurationImpl<std::chrono::duration<Rep, Period>> : std::true_type {};
template<typename T>
concept SavepointIsDuration = SavepointIsDurationImpl<T>::value;
template<SavepointIsDuration T>
void Visit(SavepointVisitor& visitor, T& item);

// std::chrono::time_point
template<typename T>
struct SavepointIsTimePointImpl : std::false_type {};
template<typename Clock, typename Duration>
struct SavepointIsTimePointImpl<std::chrono::time_point<Clock, Duration>> : std::true_type {};
template<typename T>
concept SavepointIsTimePoint = SavepointIsTimePointImpl<T>::value;
template<SavepointIsTimePoint T>
void Visit(SavepointVisitor& visitor, T& item);

// <ranges>
template<typename T>
concept SavepointIsDynamicRange = requires(T& item) { item.insert(std::ranges::end(item), std::declval<std::ranges::range_value_t<T>>()); };
template<typename T>
concept SavepointIsStaticRange = !SavepointIsDynamicRange<T> && requires(T& item) { requires !std::is_const_v<std::remove_reference_t<decltype(item[0])>>; };
template<typename T>
concept SavepointIsResizableRange = requires(T& item, int size) { item.resize(size); };
template<std::ranges::range T>
void Visit(SavepointVisitor& visitor, T& item);

// SavepointVisitor::Visit/Visit
template<typename T>
concept SavepointIsVisitable = !std::is_same_v<T, SavepointVisitor> && !std::is_base_of_v<SavepointPolymorph, T>;
template<typename T>
concept SavepointHasFreeVisit = requires(SavepointVisitor& visitor, T& item) { { Visit(visitor, item) }; };
template<typename T>
concept SavepointHasMemberVisit = requires(SavepointVisitor& visitor, T& item) { { item.Visit(visitor) }; };

// std::istream/std::ostream
template<typename T>
concept SavepointHasStreamOperators = requires(std::ostream& o, std::istream& i, T& item) { o << item; i >> item; };

// For mapping integral types to a fixed width
template<typename T>
struct SavepointFixedWidth
{
    static_assert(sizeof(T) == 0, "Missing a SavepointFixedWidth specialization");
};

template<> struct SavepointFixedWidth<bool> { using Type = uint8_t; };
template<> struct SavepointFixedWidth<char> { using Type = int8_t; };
template<> struct SavepointFixedWidth<signed char> { using Type = int8_t; };
template<> struct SavepointFixedWidth<unsigned char> { using Type = uint8_t; };
template<> struct SavepointFixedWidth<char8_t> { using Type = uint8_t; };
template<> struct SavepointFixedWidth<short> { using Type = int16_t; };
template<> struct SavepointFixedWidth<unsigned short> { using Type = uint16_t; };
template<> struct SavepointFixedWidth<char16_t> { using Type = uint16_t; };
template<> struct SavepointFixedWidth<int> { using Type = int32_t; };
template<> struct SavepointFixedWidth<unsigned int> { using Type = uint32_t; };
template<> struct SavepointFixedWidth<char32_t> { using Type = uint32_t; };
template<> struct SavepointFixedWidth<wchar_t> { using Type = uint32_t; };
template<> struct SavepointFixedWidth<long> { using Type = int64_t; };
template<> struct SavepointFixedWidth<unsigned long> { using Type = uint64_t; };
template<> struct SavepointFixedWidth<long long> { using Type = int64_t; };
template<> struct SavepointFixedWidth<unsigned long long> { using Type = uint64_t; };

// For ensuring compatibility across platforms
template<typename T>
struct SavepointPortableTypeConverter
{
    using Type = T;

    [[nodiscard]] static Type Write(T value)
    {
        return value;
    }

    [[nodiscard]] static T Read(Type value)
    {
        return value;
    }
};

// Integers to their fixed-width equivalent
template<typename T> requires std::is_integral_v<T>
struct SavepointPortableTypeConverter<T>
{
    using Type = typename SavepointFixedWidth<T>::Type;

    [[nodiscard]] static Type Write(T value)
    {
        return Type(value);
    }

    [[nodiscard]] static T Read(Type value)
    {
        return T(value);
    }
};

// Enums to underlying integers
template<typename T> requires std::is_enum_v<T>
struct SavepointPortableTypeConverter<T>
{
    using ConverterType = SavepointPortableTypeConverter<std::underlying_type_t<T>>;
    using Type = typename ConverterType::Type;

    [[nodiscard]] static Type Write(T value)
    {
        return ConverterType::Write(std::to_underlying(value));
    }

    [[nodiscard]] static T Read(Type value)
    {
        return T(ConverterType::Read(value));
    }
};

// Portable arithmetic and enum types
template<typename T>
concept SavepointIsCopyable = !SavepointIsPointer<T> && !SavepointHasFreeVisit<T> && !SavepointHasMemberVisit<T> && (std::is_arithmetic_v<T> || std::is_enum_v<T>);
template<typename T>
concept SavepointIsCopyableRange = std::ranges::contiguous_range<T> && SavepointIsCopyable<std::remove_const_t<std::ranges::range_value_t<T>>>;

template<typename T>
concept SavepointIsEntity = std::is_base_of_v<SavepointEntity, T> || SavepointIsPolymorphPointer<T, SavepointEntity>;

#ifdef SAVEPOINT_REFLECTION
template<typename T>
concept SavepointIsReflectable = SavepointIsVisitable<T> && std::is_class_v<T> && !SavepointHasFreeVisit<T> && !SavepointHasMemberVisit<T> && !SavepointHasStreamOperators<T>;
#endif

// Type name with optional overrides for readability
template<typename T>
struct SavepointTypeName { static constexpr std::string_view kValue = SavepointTypeNameOf<T>(); };
template<typename T> requires (!std::is_same_v<T, std::remove_cvref_t<T>>)
struct SavepointTypeName<T> { static constexpr std::string_view kValue = SavepointTypeName<std::remove_cvref_t<T>>::kValue; };
template<typename T> requires SavepointIsStdPointer<T>
struct SavepointTypeName<T> { static constexpr std::string_view kValue = SavepointTypeName<typename T::element_type>::kValue; };
template<>
struct SavepointTypeName<std::string> { static constexpr std::string_view kValue = "std::string"; };
template<>
struct SavepointTypeName<std::string_view> { static constexpr std::string_view kValue = "std::string_view"; };

// https://en.wikipedia.org/wiki/Fowler%E2%80%93Noll%E2%80%93Vo_hash_function
inline constexpr uint32_t kSavepointHashSeed = 2166136261u;
inline constexpr uint32_t kSavepointHashPrime = 16777619u;

[[nodiscard]] consteval uint32_t SavepointHash(std::string_view value, uint32_t hash)
{
    for (char c : value)
    {
        hash ^= static_cast<uint8_t>(c);
        hash *= kSavepointHashPrime;
    }
    return hash;
}

[[nodiscard]] consteval uint32_t SavepointHash(uint64_t value, uint32_t hash)
{
    for (size_t i = 0; i < sizeof(value); i++)
    {
        hash ^= (value >> (i * 8)) & 0xff;
        hash *= kSavepointHashPrime;
    }
    return hash;
}

#ifdef SAVEPOINT_REFLECTION
template<typename T>
[[nodiscard]] consteval uint32_t SavepointHash()
{
    using ValueT = std::remove_cv_t<T>;
    uint32_t hash = kSavepointHashSeed;
    std::string_view name = std::meta::display_string_of(^^ValueT);
    hash = SavepointHash(name.size(), hash);
    hash = SavepointHash(name, hash);
    hash = SavepointHash(sizeof(ValueT), hash);
    hash = SavepointHash(alignof(ValueT), hash);
    static constexpr auto kMembers = std::define_static_array(std::meta::nonstatic_data_members_of(^^ValueT, std::meta::access_context::current()));
    hash = SavepointHash(kMembers.size(), hash);
    template for (constexpr auto member : kMembers)
    {
        std::meta::member_offset offset = std::meta::offset_of(member);
        std::string_view memberName = std::meta::display_string_of(member);
        std::string_view memberType = std::meta::display_string_of(std::meta::type_of(member));
        hash = SavepointHash(memberName.size(), hash);
        hash = SavepointHash(memberName, hash);
        hash = SavepointHash(memberType.size(), hash);
        hash = SavepointHash(memberType, hash);
        hash = SavepointHash(offset.bytes, hash);
        hash = SavepointHash(offset.bits, hash);
        hash = SavepointHash(std::meta::bit_size_of(member), hash);
    }
    return hash;
}
#endif

// Get the type as a hash
template<typename T>
[[nodiscard]] consteval uint32_t SavepointTypeID()
{
    static constexpr std::string_view name = SavepointTypeName<T>::kValue;
    if constexpr (name.empty())
    {
        return 0;
    }
    else
    {
        return SavepointHash(name, kSavepointHashSeed);
    }
}

/** @endcond */
