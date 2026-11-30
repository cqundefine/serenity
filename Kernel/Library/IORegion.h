#pragma once

#include <AK/Assertions.h>
#include <AK/Concepts.h>
#include <AK/StdLibExtraDetails.h>
#include <AK/Types.h>

namespace Kernel {

namespace Detail {

template<typename Layout>
constexpr bool is_primitive = OneOf<Layout, u8, u16, u32, u64>;

template<typename Layout>
struct StorageOf { };

template<typename Layout>
requires is_primitive<Layout>
struct StorageOf<Layout> {
    using Type = Layout;
};

template<typename Layout>
requires requires { typename Layout::Storage; }
struct StorageOf<Layout> {
    using Type = Layout::Storage;
};

}

struct MMIOBackend {
    using IndexType = FlatPtr;

    template<typename Storage>
    ALWAYS_INLINE static Storage read(IndexType ptr)
    {
        static_assert(OneOf<Storage, u8, u16, u32, u64>);
        return *reinterpret_cast<Storage volatile*>(ptr);
    }

    template<typename Storage>
    ALWAYS_INLINE static void write(IndexType ptr, Storage value)
    {
        static_assert(OneOf<Storage, u8, u16, u32, u64>);
        *reinterpret_cast<Storage volatile*>(ptr) = value;
    }
};

template<typename Layout>
using StorageOf = Detail::StorageOf<Layout>::Type;

template<typename Layout>
struct FieldValue {
    using Storage = StorageOf<Layout>;

    Storage mask;
    Storage bits;

    constexpr FieldValue& operator|=(FieldValue const& other)
    {
        VERIFY((mask & other.mask) == 0);
        bits |= other.bits;
        mask |= other.mask;
        return *this;
    }

    constexpr FieldValue operator|(FieldValue const& other) const
    {
        FieldValue result = *this;
        result |= other;
        return result;
    }
};

template<typename Layout, u32 Position, u32 Width, typename T = u32>
struct Field {
    using RegisterLayout = Layout;
    using ValueType = T;

    using Storage = StorageOf<Layout>;

    static constexpr u32 STORAGE_BITS = sizeof(Storage) * 8;
    static_assert(Width > 0 && Position + Width <= STORAGE_BITS);

    static constexpr u32 POSITION = Position;
    static constexpr Storage MASK = Width == STORAGE_BITS ? ~Storage { 0 } : ((Storage { 1 } << Width) - 1) << Position;

    static constexpr T get(Storage raw) { return static_cast<T>((raw & MASK) >> Position); }
    static constexpr FieldValue<Layout> value(T value) { return { MASK, static_cast<Storage>((static_cast<Storage>(value) << Position) & MASK) }; }
};

template<typename Layout>
requires(!Detail::is_primitive<Layout>)
class RegisterValue {
public:
    using Storage = StorageOf<Layout>;

    constexpr RegisterValue() = default;
    constexpr RegisterValue(Storage raw)
        : m_raw(raw)
    {
    }

    constexpr RegisterValue(FieldValue<Layout> value)
        : m_raw(value.bits)
    {
    }

    constexpr Storage raw() const { return m_raw; }

    template<typename Field>
    constexpr auto get() const
    {
        static_assert(SameAs<typename Field::RegisterLayout, Layout>);
        return Field::get(m_raw);
    }

    template<typename... Values>
    constexpr void modify(Values... v)
    {
        static_assert((IsBaseOf<FieldValue<Layout>, Values> && ...));
        m_raw = static_cast<Storage>((m_raw & ~(v.mask | ...)) | (v.bits | ...));
    }

private:
    Storage m_raw;
};

template<typename Layout, u32 Offset>
struct RegisterDescription {
    using RegisterLayout = Layout;

    static constexpr u32 OFFSET = Offset;
};

template<typename Layout, u32 Offset, u32 Count>
struct RegisterArrayDescription {
    using RegisterLayout = Layout;

    static constexpr u32 OFFSET = Offset;
    static constexpr u32 COUNT = Count;
};

template<typename T, typename Storage, typename Backend>
class FieldRef {
public:
    using IndexType = Backend::IndexType;

    constexpr FieldRef(IndexType ptr, u32 position, u32 mask)
        : m_ptr(ptr)
        , m_position(position)
        , m_mask(mask)
    {
    }

    T get() const { return static_cast<T>((Backend::template read<Storage>(m_ptr) & m_mask) >> m_position); }
    void set(T value) { Backend::write(m_ptr, (Backend::template read<Storage>(m_ptr) & ~m_mask) | ((static_cast<Storage>(value) << m_position) & m_mask)); }

private:
    IndexType m_ptr;
    u32 m_position;
    Storage m_mask;
};

template<typename Layout, typename Backend>
class Register {
public:
    using Storage = StorageOf<Layout>;

    using IndexType = Backend::IndexType;

    explicit Register(IndexType ptr)
        : m_ptr(ptr)
    {
    }

    Storage raw() const { return Backend::template read<Storage>(m_ptr); }
    void write_raw(Storage value) { Backend::write(m_ptr, value); }

    template<typename Field>
    requires(!Detail::is_primitive<Layout>)
    auto get() const
    {
        static_assert(SameAs<typename Field::RegisterLayout, Layout>);
        return Field::get(Backend::template read<Storage>(m_ptr));
    }

    template<typename... Values>
    requires(!Detail::is_primitive<Layout>)
    void write(Values... v) const
    {
        static_assert((SameAs<Values, FieldValue<Layout>> && ...));
        Backend::write(m_ptr, (v.bits | ...));
    }

    template<typename... Values>
    requires(!Detail::is_primitive<Layout>)
    void modify(Values... v) const
    {
        static_assert((SameAs<Values, FieldValue<Layout>> && ...));
        Storage read = Backend::template read<Storage>(m_ptr);
        read = (read & ~(v.mask | ...)) | (v.bits | ...);
        Backend::write(m_ptr, read);
    }

    template<typename Field>
    requires(!Detail::is_primitive<Layout>)
    FieldRef<typename Field::ValueType, Storage, Backend> field() const
    {
        static_assert(SameAs<typename Field::RegisterLayout, Layout>);
        return FieldRef<typename Field::ValueType, Storage, Backend>(m_ptr, Field::POSITION, Field::MASK);
    }

private:
    IndexType m_ptr;
};

template<typename Layout, typename Backend>
class RegisterArray {
public:
    using IndexType = Backend::IndexType;

    constexpr RegisterArray(IndexType ptr, u32 count)
        : m_ptr(ptr)
        , m_count(count)
    {
    }

    constexpr u32 count() const { return m_count; }

    constexpr Register<Layout, Backend> operator[](u32 index) const
    {
        VERIFY(index < m_count);
        return Register<Layout, Backend>(m_ptr + index * sizeof(StorageOf<Layout>));
    }

private:
    IndexType m_ptr;
    u32 m_count;
};

template<typename Backend>
class IORegion {
public:
    explicit IORegion(Backend::IndexType ptr)
        : m_ptr(ptr)
    {
    }

    template<typename Description>
    constexpr Register<typename Description::RegisterLayout, Backend> reg() const
    {
        using Layout = Description::RegisterLayout;
        using Storage = StorageOf<Layout>;
        using IndexType = Backend::IndexType;
        static_assert(Description::OFFSET % sizeof(Storage) == 0);

        return Register<Layout, Backend>(reinterpret_cast<IndexType>(m_ptr + Description::OFFSET));
    }

    template<typename Description>
    constexpr RegisterArray<typename Description::RegisterLayout, Backend> array() const
    {
        using Layout = Description::RegisterLayout;
        using Storage = StorageOf<Layout>;
        using IndexType = Backend::IndexType;
        static_assert(Description::OFFSET % sizeof(Storage) == 0);

        return RegisterArray<Layout, Backend>(reinterpret_cast<IndexType>(m_ptr + Description::OFFSET), Description::COUNT);
    }

private:
    Backend::IndexType m_ptr;
};

template<typename T, typename Storage>
using MMIOFieldRef = FieldRef<T, Storage, MMIOBackend>;

using MMIORegion = IORegion<MMIOBackend>;

}
