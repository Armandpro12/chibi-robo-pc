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

/* Variable arguments, as the PowerPC EABI passes them and the original compiler reads them: the record holds the
 * counts of argument registers already used, the stack area of the arguments that did not fit, and the area where the
 * function saved its argument registers (r3..r10, then f1..f8 when CR bit 6 is set). The compiler fills it (its
 * built-in __builtin_va_info), and the runtime's __va_arg returns the address of the next argument of a class (1:
 * integer or pointer, 3: double). Declarations of cbr_decomp's include/stl/stdarg.h (CC0 1.0,
 * https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main); the same algorithm as the game's __va_arg. */
typedef struct {
    char gpr;
    char fpr;
    char reserved[2];
    char* input_arg_area;
    char* reg_save_area;
} va_list[1];
void* __va_arg(va_list list, u8 type);
#define va_start(list, last) ((void)last, __builtin_va_info(&list))
#define va_arg(list, type) (*((type*)__va_arg(list, _var_arg_typeof(type))))
#define va_end(list) ((void)0)

/* A function with variable arguments, written once for both compilers: GC_VARIADIC as its last parameter, then
 * GC_VA_LIST(list), GC_VA_START(list, last), GC_VA_ARG(list, type), GC_VA_END(list): here `...`, va_list, va_start,
 * va_arg, va_end. GC_GUEST_LOCAL(type, name): a local whose address the function gives to other code (a plain local
 * here; an object of guest memory in the clang companion). GC_GUEST_LOCAL_AT(type, name, below_entry): the same, its
 * first byte `below_entry` bytes under the current r1, which is the r1 the function is entered with as long as no other
 * guest frame is open: as in the original's frame (frame size less the local's offset: `stwu r1, -0x50(r1)`,
 * `addi r3, r1, 8`: 0x48). For a local copied with bytes nobody wrote (padding): the original copies what the stack held
 * there. */
#define GC_VARIADIC ...
#define GC_VA_LIST(list) va_list list
#define GC_VA_START(list, last) va_start(list, last)
#define GC_VA_ARG(list, type) va_arg(list, type)
#define GC_VA_END(list) va_end(list)
#define GC_GUEST_LOCAL(type, name) type name
#define GC_GUEST_LOCAL_AT(type, name, below_entry) type name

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
 *                                  dispatch): object->C::m(…). A call the original inlines is written as a plain call.
 *
 * Constructors: the original compiler constructs the bases, stores the vtable pointer, then constructs the members, on
 * its own. In the clang companion a constructor is an ordinary member function (gc_construct_<Class>), so that no host
 * object is ever created over guest memory and no host vtable is written; the same steps are then written out, in the
 * original's order. The macros of these steps leave nothing for the original compiler:
 *   GC_CONSTRUCTOR(Class)            the constructor in its class: GC_CONSTRUCTOR(C); or GC_CONSTRUCTOR(C) { … }
 *   GC_CONSTRUCTOR_OF(Class)         its definition outside the class: GC_CONSTRUCTOR_OF(C) { steps, then the body }
 *   GC_CONSTRUCT(Class, object)      constructs a base (object: *this) or a member with Class's constructor: one the
 *                                    original inlines, or one the companion defines as a guest call
 *   GC_CONSTRUCT_CALL(Class, object) the same for a constructor of this unit that the original calls
 *   GC_SET_VTABLE(vtable)            stores the vtable pointer; `vtable`: the companion's gc::global of that vtable
 * Export one with GC_DECOMP_EXPORT(name, gcsrc::constructor_entry<&C::gc_construct_C>::call, flags): it takes the object
 * and returns it, as the original does. */
#ifdef __cplusplus
#define GC_VIRTUAL(method, slot) virtual
#define GC_VIRTUAL_DESTRUCTOR(Class) virtual ~Class() {}
#define GC_VTABLE_POINTER
#define GC_VIRTUAL_CALL(object, method) (object)->method
#define GC_MEMBER_CALL(object, qualified_method) (object)->qualified_method
#define GC_CONSTRUCTOR(Class) Class()
#define GC_CONSTRUCTOR_OF(Class) Class::Class()
#define GC_CONSTRUCT(Class, object)
#define GC_CONSTRUCT_CALL(Class, object)
#define GC_SET_VTABLE(vtable)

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
#include <utility>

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

/* Variable arguments (the original compiler's branch above says what each macro is). The list is the original's: its
 * register save area and its record live in guest memory (gcsrc::va_list, a guest frame open for the function's
 * scope), filled at GC_VA_START from the entry's copy of the registers (GC_VARIADIC: gc::abi::variable_arguments, which
 * the gateway fills) as the original's prologue and __builtin_va_info fill them; GC_VA_ARG calls the game's __va_arg
 * (a function `__va_arg` the companion binds to the guest code, a call the original makes too), then reads the
 * argument where it returned. A local passed by address (GC_GUEST_LOCAL) is an object of guest memory in a guest
 * frame open until the end of its scope (gcsrc::guest_local). */
#define GC_VARIADIC ::gc::abi::variable_arguments gc_variable_arguments
#define GC_VA_LIST(list) ::gcsrc::va_list list
#define GC_VA_START(list, last) ((void)(last), (list).start(gc_variable_arguments))
#define GC_VA_ARG(list, type) (::gcsrc::va_argument<type>(__va_arg((list).record(), ::gcsrc::va_type_code<type>())))
#define GC_VA_END(list) ((void)0)
#define GC_GUEST_LOCAL(type, name)                                                                                     \
    ::gcsrc::guest_local<type> gc_guest_local_##name;                                                                  \
    type& name = *gc_guest_local_##name
#define GC_GUEST_LOCAL_AT(type, name, below_entry)                                                                     \
    ::gcsrc::guest_local<type> gc_guest_local_##name{::gcsrc::below_entry_r1{below_entry}};                            \
    type& name = *gc_guest_local_##name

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
#define GC_CONSTRUCTOR(Class) void gc_construct_##Class()
#define GC_CONSTRUCTOR_OF(Class) void Class::gc_construct_##Class()
#define GC_CONSTRUCT(Class, object) (object).gc_construct_##Class()
#define GC_CONSTRUCT_CALL(Class, object) ::gcsrc::construct_by_call<&Class::gc_construct_##Class>(object)
#define GC_SET_VTABLE(vtable) (this->gc_vtable = ::gc::ptr_cast<::gc::be<::gc::u32>>((vtable).address()))

namespace gcsrc {
/* The original's unsigned bound check (taken when `value` is past the last entry), then its jump table. */
inline u32 bounded_jump_table(u32 value, u32 count) noexcept {
    if (::gc::path::taken(value > count - 1))
        return value;
    return ::gc::path::jump_table(value, count);
}

/* GC_CALL: an argument given by a host pointer (`&local`, `&object->field`) is passed as call_guest passes it: the guest
 * address of the object, or of a slot of the call's guest frame that holds the local (copied back after the call). */
template <auto Function> struct decompiled_call {
    template <class... A> auto operator()(A... args) const {
        if constexpr ((std::is_pointer_v<A> || ...)) {
            ::gc::abi::guest_frame frame;
            const auto convert = [&frame](auto argument) {
                if constexpr (std::is_pointer_v<decltype(argument)>)
                    return ::gc::abi::frame_argument(frame, argument);
                else
                    return argument;
            };
            /* braces: converted from left to right, as in call_guest */
            const std::tuple converted{convert(args)...};
            frame.enter();
            return std::apply([](auto... a) { return ::gc::abi::call<Function>(a...); }, converted);
        } else {
            return ::gc::abi::call<Function>(args...);
        }
    }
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

/* A constructor as the gateway sees it: a free function that takes the object and returns it. */
template <auto Constructor> struct constructor_entry;
template <class C, void (C::*Constructor)()> struct constructor_entry<Constructor> {
    static ::gc::ptr<C> call(::gc::ptr<C> self) {
        (::gc::to_host(self)->*Constructor)();
        return self;
    }
};

/* GC_CONSTRUCT_CALL: through the gateway, on a base or a member of the object being constructed. */
template <auto Constructor> struct constructed_class;
template <class C, void (C::*Constructor)()> struct constructed_class<Constructor> { using type = C; };
template <auto Constructor> void construct_by_call(typename constructed_class<Constructor>::type& object) {
    ::gc::abi::call<&constructor_entry<Constructor>::call>(::gc::address_of(object));
}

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

/* --- locals in guest memory, variable arguments ------------------------------------------------------------------ */
/* An object of type T in a guest frame of its own, open from construction to destruction (lowering r1 under the
 * frames already open): code that gets its address (guest code, or decompiled code through the oracle) reads and
 * writes guest memory there, as the original's local in its own frame. Left as the stack holds it, like that local. */
struct below_entry_r1 {
    u32 bytes;
};
template <class T> class guest_local {
    ::gc::abi::guest_frame frame_;
    T* object_;

public:
    guest_local() : object_(::gc::to_host(::gc::ptr_from_guest_address<T>(frame_.reserve(sizeof(T))))) { frame_.enter(); }
    explicit guest_local(below_entry_r1 place)
        : object_(::gc::to_host(::gc::ptr_from_guest_address<T>(frame_.reserve_at(sizeof(T), place.bytes)))) {
        frame_.enter();
    }
    guest_local(const guest_local&) = delete;
    guest_local& operator=(const guest_local&) = delete;
    T& operator*() const { return *object_; }
};

/* The record of a va_list as the original compiler lays it out (the original compiler's branch above). */
struct va_record {
    ::gc::be<u8> gpr;
    ::gc::be<u8> fpr;
    ::gc::be<u8> reserved[2];
    ::gc::be<u32> input_arg_area;
    ::gc::be<u32> reg_save_area;
};
static_assert(sizeof(va_record) == 12, "va_list record of the original compiler");

/* A va_list and its register save area, in one guest frame: the save area (r3..r10 then f1..f8, as __va_arg reads it)
 * and the record, two slots (the oracle compares the record by its bytes, a slot of its own). */
class va_list {
    ::gc::abi::guest_frame frame_;
    u32 save_area_;
    u32 record_;

public:
    static constexpr u32 save_area_size = 8 * 4 + 8 * 8;
    va_list() : save_area_(frame_.reserve(save_area_size)), record_(frame_.reserve(sizeof(va_record))) { frame_.enter(); }
    va_list(const va_list&) = delete;
    va_list& operator=(const va_list&) = delete;
    /* va_start: the original's prologue stores r3..r10, and f1..f8 only when CR bit 6 is set (bc 4,6 over the stfd);
     * __builtin_va_info writes the counts of named argument registers with the reserved bytes 0 in one word, then the
     * stack area of the caller (entry r1 + 8) and the save area. */
    void start(const ::gc::abi::variable_arguments& arguments) const {
        for (u32 i = 0; i < 8; i++)
            ::gc::store(*::gc::ptr_from_guest_address<::gc::be<u32>>(save_area_ + 4 * i), arguments.gpr[i]);
        if (arguments.fprs_passed)
            for (u32 i = 0; i < 8; i++)
                ::gc::store(*::gc::ptr_from_guest_address<::gc::be<::gc::u64>>(save_area_ + 32 + 8 * i), arguments.fpr[i]);
        ::gc::store(*::gc::ptr_from_guest_address<::gc::be<u32>>(record_),
                    (u32{arguments.named_gprs} << 24) | (u32{arguments.named_fprs} << 16));
        va_record& r = *::gc::to_host(record());
        ::gc::store(r.input_arg_area, arguments.stack_area);
        ::gc::store(r.reg_save_area, save_area_);
    }
    ::gc::ptr<va_record> record() const { return ::gc::ptr_from_guest_address<va_record>(record_); }
};

/* The class __va_arg reads an argument of type T as (the original compiler's _var_arg_typeof): 3 for a double, 1 for
 * an integer, an enumeration or a pointer of at most 32 bits [verified for double, u32 and void* on the game's calls];
 * the other classes (64-bit integers, structures) are not needed yet. */
template <class T> constexpr u8 va_type_code() {
    static_assert(std::is_same_v<T, f64> || std::is_pointer_v<T> ||
                      ((std::is_integral_v<T> || std::is_enum_v<T>) && sizeof(T) <= 4 && !std::is_same_v<T, bool>),
                  "gcsrc: va_arg of a double, a 32-bit integer or enumeration, or a pointer only");
    return std::is_same_v<T, f64> ? 3 : 1;
}
/* The argument __va_arg points at: a pointer as a guest pointer, any other type as its big-endian value. */
template <class T> auto va_argument(::gc::ptr<void> where) {
    if constexpr (std::is_pointer_v<T>)
        return ::gc::ptr_from_guest_address<std::remove_pointer_t<T>>(
            ::gc::load(*::gc::ptr_cast<::gc::be<u32>>(where)));
    else
        return static_cast<T>(::gc::load(*::gc::ptr_cast<::gc::be<T>>(where)));
}

/* --- calls of guest functions with the source's arguments ------------------------------------------------------- */
/* An argument as a guest register holds it: a field's value, a guest pointer, the address of a game global; then, in
 * the call's guest frame (gc::abi::frame_argument), the guest address of an object given by a host pointer (a field
 * or `this` in guest memory as it is; a local of the decompiled code copied into a slot, and back after the call),
 * or of a copy of an aggregate passed by value. */
/* A 64-bit integer the original passes in two registers, said so explicitly: guest_argument refuses a bare one. */
struct register_pair {
    ::gc::u64 value;
};
/* sizeof is 64 bits here and 32 bits for the original compiler, which converts it to the parameter's type: a wrapper
 * that forwards its arguments would pass it in two registers and shift the arguments after it. */
template <class T> constexpr void check_guest_argument() {
    static_assert(!(std::is_integral_v<T> && sizeof(T) > 4),
                  "gcsrc: 64-bit integer passed to a guest function, in two registers. If the original passes 32 bits "
                  "(sizeof), declare the wrapper's parameter as u32; if it passes 64 bits, use gcsrc::register_pair{value}");
}
template <class T> T guest_argument(T value) {
    check_guest_argument<T>();
    return value;
}
template <class T> T guest_argument(::gc::be<T> value) {
    check_guest_argument<T>();
    return ::gc::load(value);
}
inline ::gc::u64 guest_argument(register_pair pair) { return pair.value; }
template <class T, auto Id> auto guest_argument(const ::gc::global<T, Id>& global) { return global.address(); }

/* True for an aggregate passed by value: no overload of guest_argument turns it into something else (the address of a
 * global, of a function). */
template <class T> inline constexpr bool is_aggregate_by_value = [] {
    if constexpr (::gc::abi::detail::is_aggregate_argument_v<T>)
        return std::is_same_v<decltype(guest_argument(std::declval<const T&>())), T>;
    else
        return false;
}();
/* guest_argument, but an aggregate stays the caller's object: frame_argument copies it by words from where it is. */
template <class T> decltype(auto) unframed_argument(const T& argument) {
    if constexpr (is_aggregate_by_value<T>)
        return (argument);
    else
        return guest_argument(argument);
}
/* `call(converted arguments...)` with the guest frame of the call open. */
template <class Call, class... A> decltype(auto) with_guest_arguments(Call call, const A&... args) {
    ::gc::abi::guest_frame frame;
    /* braces: the arguments are converted (and their slots placed) from left to right */
    const std::tuple converted{::gc::abi::frame_argument(frame, unframed_argument(args))...};
    frame.enter();
    return std::apply(call, converted);
}

/* Two forms: the arguments by value, or by reference when one of them is an aggregate (a C++ copy of an aggregate loses
 * its padding). By reference, a field given as an argument is read once all the arguments are evaluated. */
template <class R, class... A>
    requires(!is_aggregate_by_value<A> && ...)
R call_guest(u32 address, A... args) {
    return with_guest_arguments([address](auto... a) { return ::gc::abi::call_guest<R>(address, a...); }, args...);
}
template <class R, class... A>
    requires(is_aggregate_by_value<A> || ...)
R call_guest(u32 address, const A&... args) {
    return with_guest_arguments([address](auto... a) { return ::gc::abi::call_guest<R>(address, a...); }, args...);
}
template <class... A>
    requires(!is_aggregate_by_value<A> && ...)
[[noreturn]] void call_guest_no_return(u32 address, A... args) {
    with_guest_arguments([address](auto... a) { ::gc::abi::call_no_return(address, a...); }, args...);
    __builtin_unreachable();
}
template <class... A>
    requires(is_aggregate_by_value<A> || ...)
[[noreturn]] void call_guest_no_return(u32 address, const A&... args) {
    with_guest_arguments([address](auto... a) { ::gc::abi::call_no_return(address, a...); }, args...);
    __builtin_unreachable();
}
} // namespace gcsrc

#endif

#endif /* GCSRC_H */
