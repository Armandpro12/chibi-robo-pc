/* Two-mode prelude of a decompiled unit written once for two compilers (matching pilot, option A).
 *
 * The same source file is compiled:
 *   - by the console's original compiler (__MWERKS__ defined), to check that it gives the original machine code
 *     (tools/mwcc_match.py, local only): plain C types, plain pointers, direct calls;
 *   - by clang, inside a companion file of the game (C++ only), into the mixed executable: the same names then stand
 *     for the guest memory layer (gc::be, gc::ptr, gc::global, decomp/gc_mem.h) and the guest calls
 *     (decomp/gc_abi.h), and the branch markers feed the oracle's path walk (decomp/gc_path.h).
 *
 * Generic: no game name, address or structure. Only what the original compiler accepts may appear outside the
 * clang branch: C89-style C (no C++11, no <cstdint>, no // comments needed). */
#ifndef GCSRC_H
#define GCSRC_H

#if defined(__MWERKS__)

#define GC_ORIGINAL_COMPILER 1

typedef signed char s8;
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef float f32;
typedef double f64;

/* Guest layout of a field or global: the plain type on the console. */
#define BE(type) type
/* Pointer stored in guest memory (a field or a parameter that designates guest data). */
#define PTR(type) type*

/* Branch markers: the condition itself; the original compiler produces the branches. */
#define GC_TAKEN(condition) (condition)
#define GC_FALLS_THROUGH(condition) (condition)
/* switch lowered by the original compiler: `replay` is used only by clang (it records the original's branches). */
#define GC_PATH_SWITCH(value, replay) (value)
/* switch lowered to a bound check and a jump table of `count` entries. */
#define GC_PATH_JUMP_TABLE(value, count) (value)
/* Call of another decompiled function where the original makes a call (not where it inlines the callee). */
#define GC_CALL(function) function

#ifndef NULL
#define NULL 0
#endif

/* Single-precision arithmetic the original does with fmuls, fsubs, fadds (operands in the instruction's order: frA, frC
 * for a product); the absolute value of a float, compared in double precision (the compiler's intrinsic). */
#define GC_FMULS(a, c) ((a) * (c))
#define GC_FSUBS(a, b) ((a) - (b))
#define GC_FADDS(a, b) ((a) + (b))
/* Double-precision add (fadd frA, frB) and rounding of a double to single precision (frsp). */
#define GC_FADD(a, b) ((f64)(a) + (f64)(b))
#define GC_FRSP(x) ((f32)(x))
/* Double-precision product (fmul frA, frC) and conversion of a float to a word toward zero (fctiwz, then the low
 * word read back). */
#define GC_FMUL(a, c) ((f64)(a) * (f64)(c))
#define GC_FCTIWZ(x) ((s32)(x))
#define GC_FABS(x) __fabs(x)

/* A pointer to a C function stored in guest memory (a field of a class description, a callback), called like a
 * function: GC_FUNCTION_POINTER(result, name, (parameters)) declares it. GC_GUEST_FUNCTION(name, function) is the
 * address of `function` stored into such a field: the function itself here; in the clang companion, `name` (the
 * guest address of the original, an object with address()). */
#define GC_FUNCTION_POINTER(result, name, parameters) result(*name) parameters
#define GC_GUEST_FUNCTION(name, function) function
/* Conversion of a pointer to guest data into a pointer to another type (a C cast). */
#define GC_PTR_CAST(type, pointer) ((type*)(pointer))
/* Pointer to an object of guest memory (a global of the unit, a field): `&object`. */
#define GC_ADDRESS_OF(object) (&(object))

/* Text the source passes to a function (a message, a format): the literal itself here. In the clang companion the
 * same place names `name`, the game's copy of that text in guest memory (an extern global of the version's table). */
#define GC_TEXT(name, literal) literal
/* A field the console's code re-reads at every access (written by an interrupt or a callback). */
#define GC_VOLATILE volatile

/* C++ classes with virtual functions (C++ sources only), in the original compiler's layout: the class is a real C++
 * class here, and the compiler makes its vtable, its type descriptor (RTTI) and the inline destructor from these
 * declarations. In the clang companion the same class is a guest view without `virtual`: its vtable pointer is an
 * explicit field where the original compiler puts it, and a virtual call reads the guest vtable.
 *   GC_VIRTUAL(method, slot)       before a declaration: `virtual`; `slot` is the method's place in the vtable (0 is
 *                                  the destructor), read by the clang view only
 *   GC_VIRTUAL_DESTRUCTOR(Class)   the class's inline virtual destructor (compiled where the class is used)
 *   GC_VTABLE_POINTER              where the original compiler puts the vtable pointer (nothing here: it is implicit)
 *   GC_VIRTUAL_CALL(object, m)(…)  a virtual call the original makes: object->m(…)
 *   GC_MEMBER_CALL(object, C::m)(…) a call the original makes to a member function named with its class (no virtual
 *                                  dispatch): object->C::m(…). A call the original inlines is written as a plain call. */
#ifdef __cplusplus
#define GC_VIRTUAL(method, slot) virtual
#define GC_VIRTUAL_DESTRUCTOR(Class) virtual ~Class() {}
#define GC_VTABLE_POINTER
#define GC_VIRTUAL_CALL(object, method) (object)->method
#define GC_MEMBER_CALL(object, qualified_method) (object)->qualified_method

/* The two pointer helpers of the guest memory layer (decomp/gc_mem.h) the source may use, as plain C++ here. */
namespace gc {
template <class T> inline T* address_of(T& object) { return &object; }
template <class U, class T> inline U* ptr_cast(T* pointer) { return (U*)pointer; }
}
#endif

#else /* clang: the mixed executable */

#include "decomp/gc_abi.h"
#include "decomp/gc_mem.h"
#include "decomp/gc_float.h"
#include "decomp/gc_path.h"

#include <cmath>
#include <tuple>
#include <type_traits>

#define GC_ORIGINAL_COMPILER 0

using s8 = gc::s8;
using u8 = gc::u8;
using s16 = gc::s16;
using u16 = gc::u16;
using s32 = gc::s32;
using u32 = gc::u32;
using f32 = float;
using f64 = double;

#define BE(type) gc::be<type>
#define PTR(type) gc::ptr<type>

#define GC_TAKEN(condition) ::gc::path::taken(condition)
#define GC_FALLS_THROUGH(condition) ::gc::path::falls_through(condition)
/* `replay(value)` marks every branch the original takes to reach the case of `value`, and returns `value`. */
#define GC_PATH_SWITCH(value, replay) replay(value)
#define GC_PATH_JUMP_TABLE(value, count) ::gcsrc::bounded_jump_table((value), (count))
/* Through the ABI gateway (gc::abi::call), as the oracle expects a call the original makes: counted, with its cost. */
#define GC_CALL(function) ::gcsrc::decompiled_call<&function>{}

#define GC_TEXT(name, literal) name
/* Single-precision operations with the console's results (decomp/gc_float.h): the companion defines GC_FP_MODE, the
 * floating-point mode (FPSCR[NI]) the game runs with, before it includes the source. */
#define GC_FMULS(a, c) ::gc::fp::fmuls(GC_FP_MODE, (a), (c))
#define GC_FSUBS(a, b) ::gc::fp::fsubs(GC_FP_MODE, (a), (b))
#define GC_FADDS(a, b) ::gc::fp::fadds(GC_FP_MODE, (a), (b))
#define GC_FADD(a, b) ::gc::fp::fadd(GC_FP_MODE, (a), (b))
#define GC_FRSP(x) ::gc::fp::frsp(GC_FP_MODE, (x))
#define GC_FMUL(a, c) ::gc::fp::fmul(GC_FP_MODE, (a), (c))
#define GC_FCTIWZ(x) ::gc::fp::fctiwz(x)
#define GC_FABS(x) ::std::fabs(static_cast<double>(x))
#define GC_FUNCTION_POINTER(result, name, parameters) ::gcsrc::guest_function_pointer<result parameters> name
#define GC_GUEST_FUNCTION(name, function) name
#define GC_PTR_CAST(type, pointer) ::gc::ptr_cast<type>(pointer)
#define GC_ADDRESS_OF(object) ::gc::address_of(object)
/* Every access of a guest field is a load or a store of guest memory (gc_mem.h): none is kept in a register across
 * a call. */
#define GC_VOLATILE

/* Classes with virtual functions: a guest view. gc_vtable is the guest address of the vtable (CodeWarrior's layout:
 * type descriptor, offset, then one function address per slot); a virtual call reads the slot's address there and
 * calls it through the gateway (gc::abi::call_address: the decompiled function registered at that address, or the
 * guest code), passing the object as a pointer to the class that holds the vtable pointer. */
#define GC_VIRTUAL(method, slot) static constexpr ::gc::u32 gc_vtable_slot_##method = (slot);
#define GC_VIRTUAL_DESTRUCTOR(Class)
#define GC_VTABLE_POINTER ::gc::ptr<::gc::be<::gc::u32>> gc_vtable;
#define GC_VIRTUAL_CALL(object, method)                                                                                \
    ::gcsrc::virtual_function<&::gcsrc::pointee_t<decltype(object)>::method>(                                         \
        (object), ::gcsrc::pointee_t<decltype(object)>::gc_vtable_slot_##method)
#define GC_MEMBER_CALL(object, qualified_method) ::gcsrc::member_call<&qualified_method>((object))

namespace gcsrc {
/* The original's unsigned bound check (taken when `value` is past the last entry), then its jump table. */
inline u32 bounded_jump_table(u32 value, u32 count) noexcept {
    if (::gc::path::taken(value > count - 1))
        return value;
    return ::gc::path::jump_table(value, count);
}

template <auto Function> struct decompiled_call {
    template <class... A> auto operator()(A... args) const { return ::gc::abi::call<Function>(args...); }
};

/* --- classes with virtual functions ---------------------------------------------------------------------------- */
template <class P> struct pointee_of;
template <class T> struct pointee_of<T*> { using type = T; };
template <class T> struct pointee_of<::gc::ptr<T>> { using type = T; };
template <class P> using pointee_t = typename pointee_of<std::remove_cvref_t<P>>::type;

template <class T> T* host_object(T* object) { return object; }
template <class T> T* host_object(const ::gc::ptr<T>& object) { return ::gc::to_host(object); }

template <class M> struct member_class;
template <class C, class T> struct member_class<T C::*> { using type = C; };

/* The class that declares the vtable pointer (gc_vtable), from which C derives; C itself for a class without one. */
template <class C, class = void> struct vtable_root { using type = C; };
template <class C> struct vtable_root<C, std::void_t<decltype(&C::gc_vtable)>> {
    using type = typename member_class<decltype(&C::gc_vtable)>::type;
};

/* A member function as the gateway sees it: a free function whose first parameter is the object, as a pointer to
 * its vtable root (every override of a slot then has the same C++ type, so gc::abi::call_address finds it). Export
 * it with GC_DECOMP_EXPORT(name, gcsrc::method_entry<&Class::Method>::call, flags). */
template <auto Method> struct method_entry;
template <class C, class R, class... P, R (C::*Method)(P...)> struct method_entry<Method> {
    using root = typename vtable_root<C>::type;
    static R call(::gc::ptr<root> self, P... args) { return (static_cast<C*>(::gc::to_host(self))->*Method)(args...); }
};

template <auto Method> class virtual_function;
template <class C, class R, class... P, R (C::*Method)(P...)> class virtual_function<Method> {
    using root = typename vtable_root<C>::type;
    root* object_;
    u32 slot_;

public:
    template <class O> virtual_function(const O& object, u32 slot) : object_(host_object(object)), slot_(slot) {}
    R operator()(P... args) const {
        // CodeWarrior's vtable: the type descriptor, the offset of the object in the complete one, then the slots.
        const u32 function = object_->gc_vtable[2 + slot_];
        return ::gc::abi::call_address<R, ::gc::ptr<root>, P...>(function, ::gc::address_of(*object_), args...);
    }
};

/* A call the original makes to a member function by its qualified name (not inlined, no virtual dispatch). */
template <auto Method> class member_call;
template <class C, class R, class... P, R (C::*Method)(P...)> class member_call<Method> {
    using root = typename vtable_root<C>::type;
    root* object_;

public:
    template <class O> explicit member_call(const O& object) : object_(host_object(object)) {}
    R operator()(P... args) const {
        return ::gc::abi::call<&method_entry<Method>::call>(::gc::address_of(*object_), args...);
    }
};

/* --- C function pointers stored in guest memory --------------------------------------------------------------- */
/* The guest address of a function, called through the gateway (gc::abi::call_address: the decompiled function
 * registered at that address, or the guest code). Assigned from an object that gives a guest address (address()). */
template <class F> class guest_function_pointer;
template <class R, class... P> class guest_function_pointer<R(P...)> {
    ::gc::be<u32> address_;

public:
    u32 address() const { return ::gc::load(address_); }
    template <class A> guest_function_pointer& operator=(const A& function) {
        address_ = function.address();
        return *this;
    }
    R operator()(P... args) const { return ::gc::abi::call_address<R, P...>(address(), args...); }
};
/* Passed to a guest function: its guest address. */
template <class F> u32 guest_argument(const guest_function_pointer<F>& function) { return function.address(); }

/* --- calls of guest functions with the source's arguments ------------------------------------------------------- */
/* An argument as a guest register holds it: a field's value, a guest pointer, the address of a game global; then, in
 * the call's guest frame (gc::abi::frame_argument), the guest address of an object given by a host pointer (a field
 * or `this` in guest memory as it is; a local of the decompiled code copied into a slot, and back after the call),
 * or of a copy of an aggregate passed by value. */
template <class T> T guest_argument(T value) { return value; }
template <class T> T guest_argument(::gc::be<T> value) { return ::gc::load(value); }
template <class T, auto Id> auto guest_argument(const ::gc::global<T, Id>& global) { return global.address(); }

template <class R, class... A> R call_guest(u32 address, A... args) {
    ::gc::abi::guest_frame frame;
    /* braces: the arguments are converted (and their slots placed) from left to right */
    const std::tuple converted{::gc::abi::frame_argument(frame, guest_argument(args))...};
    frame.enter();
    return std::apply([address](auto... a) { return ::gc::abi::call_guest<R>(address, a...); }, converted);
}
template <class... A> [[noreturn]] void call_guest_no_return(u32 address, A... args) {
    ::gc::abi::guest_frame frame;
    const std::tuple converted{::gc::abi::frame_argument(frame, guest_argument(args))...};
    frame.enter();
    std::apply([address](auto... a) { ::gc::abi::call_no_return(address, a...); }, converted);
    __builtin_unreachable();
}
} // namespace gcsrc

#endif

#endif /* GCSRC_H */
