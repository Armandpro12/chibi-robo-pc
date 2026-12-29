// Clang companion of quatlib.c (HSD quaternions): binds the functions the unit calls to guest code, compiles the unit
// inside a namespace, then exports its functions to the gateway (option A, decisions.md 2026-12-13; same pattern as
// wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_quatlib {

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

#include "quatlib.h"

static_assert(sizeof(Quaternion) == 0x10 && offsetof(Quaternion, y) == 4 && offsetof(Quaternion, z) == 8 &&
                  offsetof(Quaternion, w) == 0xC,
              "field offsets of Quaternion read in the original code");
static_assert(offsetof(Vec3, y) == 4 && offsetof(Vec3, z) == 8, "field offsets of Vec3 read in the original code");

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define QUATLIB_GUEST(result, name, id)                                                                               \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
QUATLIB_GUEST(f64, cos, global_id::msl_cos)
QUATLIB_GUEST(f64, sin, global_id::msl_sin)
QUATLIB_GUEST(f64, acos, global_id::msl_acos)
#undef QUATLIB_GUEST

#include "quatlib.c"

} // namespace hsd_quatlib

GC_DECOMP_EXPORT(euler_to_quat, hsd_quatlib::EulerToQuat, gc::abi::flag_none);
GC_DECOMP_EXPORT(quat_slerp, hsd_quatlib::QuatSlerp, gc::abi::flag_path_marked);
