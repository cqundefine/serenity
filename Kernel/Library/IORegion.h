/*
 * Copyright (c) 2026, Undefine <undefine@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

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
struct StorageOf {
    static_assert(false);
};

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

template<typename S>
struct StorageMember {
    using Storage = S;
};

template<>
struct StorageMember<void> { };

}

template<typename Layout>
using StorageOf = Detail::StorageOf<Layout>::Type;

struct MMIOBackend {
    using IndexType = FlatPtr;
    struct Context { };

    template<typename Storage>
    ALWAYS_INLINE static Storage read(Context const&, IndexType ptr)
    {
        static_assert(OneOf<Storage, u8, u16, u32, u64>);
        return *reinterpret_cast<Storage volatile*>(ptr);
    }

    template<typename Storage>
    ALWAYS_INLINE static void write(Context const&, IndexType ptr, Storage value)
    {
        static_assert(OneOf<Storage, u8, u16, u32, u64>);
        *reinterpret_cast<Storage volatile*>(ptr) = value;
    }
};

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
    requires(!Detail::is_primitive<Layout>)
    constexpr auto get() const
    {
        static_assert(SameAs<typename Field::RegisterLayout, Layout>);
        return Field::get(m_raw);
    }

    template<typename... Values>
    requires(!Detail::is_primitive<Layout>)
    constexpr void modify(Values... v)
    {
        static_assert((IsBaseOf<FieldValue<Layout>, Values> && ...));
        m_raw = static_cast<Storage>((m_raw & ~(v.mask | ...)) | (v.bits | ...));
    }

private:
    Storage m_raw;
};

template<typename Layout, u32 Offset, typename Storage = void>
struct RegisterDescription : Detail::StorageMember<Storage> {
    using RegisterLayout = Layout;

    static constexpr u32 OFFSET = Offset;
};

template<typename Layout, u32 Offset, u32 Count>
struct RegisterArrayDescription {
    using RegisterLayout = Layout;

    static constexpr u32 OFFSET = Offset;
    static constexpr u32 COUNT = Count;
};

template<typename Group, u32 Offset>
struct RegisterGroupDescription {
    using RegisterGroup = Group;

    static constexpr u32 OFFSET = Offset;
};

template<typename T, typename Storage, typename Backend>
class FieldRef {
public:
    using IndexType = Backend::IndexType;
    using Context = Backend::Context;

    constexpr FieldRef(Context const& context, IndexType ptr, u32 position, u32 mask)
        : m_context(context)
        , m_ptr(ptr)
        , m_position(position)
        , m_mask(mask)
    {
    }

    T get() const { return static_cast<T>((Backend::template read<Storage>(m_context, m_ptr) & m_mask) >> m_position); }
    void set(T value) const { Backend::write(m_context, m_ptr, static_cast<Storage>((Backend::template read<Storage>(m_context, m_ptr) & ~m_mask) | ((static_cast<Storage>(value) << m_position) & m_mask))); }

private:
    [[no_unique_address]] Context m_context;
    IndexType m_ptr;
    u32 m_position;
    Storage m_mask;
};

template<typename Layout, typename Backend>
class Register {
public:
    using Storage = StorageOf<Layout>;

    using IndexType = Backend::IndexType;
    using Context = Backend::Context;

    explicit Register(Context const& context, IndexType ptr)
        : m_context(context)
        , m_ptr(ptr)
    {
    }

    ALWAYS_INLINE Storage raw() const { return Backend::template read<Storage>(m_context, m_ptr); }
    ALWAYS_INLINE void write_raw(Storage value) const { Backend::write(m_context, m_ptr, value); }

    ALWAYS_INLINE RegisterValue<Layout> value() const
    {
        return RegisterValue<Layout>(raw());
    }

    template<typename Field>
    requires(!Detail::is_primitive<Layout>)
    auto get() const
    {
        static_assert(SameAs<typename Field::RegisterLayout, Layout>);
        return Field::get(Backend::template read<Storage>(m_context, m_ptr));
    }

    template<typename... Values>
    requires(!Detail::is_primitive<Layout>)
    void write(Values... v) const
    {
        static_assert((SameAs<Values, FieldValue<Layout>> && ...));
        Backend::write(m_context, m_ptr, static_cast<Storage>((v.bits | ...)));
    }

    template<typename... Values>
    requires(!Detail::is_primitive<Layout>)
    void modify(Values... v) const
    {
        static_assert((SameAs<Values, FieldValue<Layout>> && ...));
        Storage read = Backend::template read<Storage>(m_context, m_ptr);
        read = (read & ~(v.mask | ...)) | (v.bits | ...);
        Backend::write(m_context, m_ptr, read);
    }

    template<typename Field>
    requires(!Detail::is_primitive<Layout>)
    FieldRef<typename Field::ValueType, Storage, Backend> field() const
    {
        static_assert(SameAs<typename Field::RegisterLayout, Layout>);
        return FieldRef<typename Field::ValueType, Storage, Backend>(m_context, m_ptr, Field::POSITION, Field::MASK);
    }

    IndexType index() const { return m_ptr; }

private:
    [[no_unique_address]] Context m_context;
    IndexType m_ptr;
};

template<typename Layout, typename Backend>
class RegisterArray {
public:
    using IndexType = Backend::IndexType;
    using Context = Backend::Context;

    constexpr RegisterArray(Context const& context, IndexType ptr, u32 count)
        : m_context(context)
        , m_ptr(ptr)
        , m_count(count)
    {
    }

    constexpr u32 count() const { return m_count; }

    constexpr Register<Layout, Backend> operator[](u32 index) const
    {
        VERIFY(index < m_count);
        return Register<Layout, Backend>(m_context, m_ptr + index * sizeof(StorageOf<Layout>));
    }

private:
    [[no_unique_address]] Context m_context;
    IndexType m_ptr;
    u32 m_count;
};

template<typename Backend>
class IORegion;

template<typename Group, typename Backend>
class RegisterGroup : public IORegion<Backend> {
public:
    using IORegion<Backend>::IORegion;
};

template<typename Backend>
class IORegion {
public:
    explicit IORegion(Backend::IndexType ptr, Backend::Context const& context = {})
        : m_context(context)
        , m_ptr(ptr)
    {
    }

    template<typename Description>
    constexpr Register<typename Description::RegisterLayout, Backend> reg() const
    {
        using Layout = Description::RegisterLayout;
        using Storage = StorageOf<Layout>;
        using IndexType = Backend::IndexType;
        static_assert(Description::OFFSET % sizeof(Storage) == 0);

        return Register<Layout, Backend>(m_context, static_cast<IndexType>(m_ptr + Description::OFFSET));
    }

    template<typename Layout>
    constexpr Register<Layout, Backend> reg(u32 offset) const
    {
        using Storage = StorageOf<Layout>;
        using IndexType = Backend::IndexType;
        VERIFY(offset % sizeof(Storage) == 0);

        return Register<Layout, Backend>(m_context, static_cast<IndexType>(m_ptr + offset));
    }

    template<typename Description, typename... Values>
    constexpr void modify_reg(Values... values) const
    {
        reg<Description>().modify(values...);
    }

    template<typename Description, typename... Values>
    constexpr void write_reg(Values... values) const
    {
        reg<Description>().write(values...);
    }

    template<typename Description>
    constexpr RegisterArray<typename Description::RegisterLayout, Backend> array() const
    {
        using Layout = Description::RegisterLayout;
        using Storage = StorageOf<Layout>;
        using IndexType = Backend::IndexType;
        static_assert(Description::OFFSET % sizeof(Storage) == 0);

        return RegisterArray<Layout, Backend>(m_context, static_cast<IndexType>(m_ptr + Description::OFFSET), Description::COUNT);
    }

    template<typename Layout>
    constexpr RegisterArray<Layout, Backend> array(u32 offset, u32 count) const
    {
        using Storage = StorageOf<Layout>;
        using IndexType = Backend::IndexType;
        VERIFY(offset % sizeof(Storage) == 0);

        return RegisterArray<Layout, Backend>(m_context, static_cast<IndexType>(m_ptr + offset), count);
    }

    template<typename Description>
    constexpr RegisterGroup<typename Description::RegisterGroup, Backend> group() const
    {
        return RegisterGroup<typename Description::RegisterGroup, Backend>(m_ptr + Description::OFFSET, m_context);
    }

private:
    [[no_unique_address]] Backend::Context m_context;
    Backend::IndexType m_ptr;
};

template<typename T, typename Storage>
using MMIOFieldRef = FieldRef<T, Storage, MMIOBackend>;

template<typename Layout>
using MMIORegister = Register<Layout, MMIOBackend>;

template<typename Group>
using MMIORegisterGroup = RegisterGroup<Group, MMIOBackend>;

using MMIORegion = IORegion<MMIOBackend>;

}
