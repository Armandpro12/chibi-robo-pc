// The game's light (game/system/clight.cpp): CLight, an HSD light object with its own positions and colours, and
// CShadow, the shadow it makes.
//
// One source for two compilers (runtime/core/decomp/gcsrc.h); clang compiles it through clight_exports.cpp. Class
// names: the game's type descriptors (RTTI); function names say what the functions do [hypothesis]; HSD names: see
// clight.h. Function order: the original's. Written from the disassembly of both versions.
#include "decomp/gcsrc.h"
#include "clight.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CLight_Detach(CLight* self);
void CLight_Init(CLight* self, u32 flags, s32 makes_shadow);
void CShadow_AddRect(CShadow* self, const Vec* position, f32 top, f32 bottom, f32 left, f32 right);
void CShadow_Init(CShadow* self, HSD_LObj* light);

void CShadow_Release(CShadow* self);
void HSD_LObjSetFlags(HSD_LObj* lobj, u32 flags);
void HSD_LObjSetColor(HSD_LObj* lobj, GXColor color);
void HSD_LObjSetSpot(HSD_LObj* lobj, f32 cutoff, s32 spot_func);
void HSD_LObjSetDistAttn(HSD_LObj* lobj, f32 ref_dist, f32 ref_br, s32 dist_func);
void HSD_ViewingRectAddRect(void* rect, const Vec* position, f32 top, f32 bottom, f32 left, f32 right);
ShadowObject* HSD_ShadowAlloc();
void HSD_ShadowSetSize(ShadowObject* shadow, u16 width, u16 height);
void HSD_ShadowSetActive(ShadowObject* shadow, s32 active);
void HSD_CObjSetProjectionType(void* cobj, u8 projection_type);
void HSD_CObjSetNear(void* cobj, f32 near_plane);
void HSD_CObjSetFar(void* cobj, f32 far_plane);
void __assert(const char* file, s32 line, const char* expression);
}
#endif

void CShadow_Init(PTR(CShadow) self, PTR(HSD_LObj) light);

// Projections of an HSD camera (sysdolphin/baselib/cobj.h), and the last argument of the two attenuation functions.
enum { PROJ_FRUSTUM = 2, PROJ_ORTHO = 3 };
enum { ATTENUATION_FUNCTION = 3 };

// The HSD light object a CLight starts with, and the HSD shadow of a CShadow.
#define LIGHT_OBJECT(light) GC_PTR_CAST(HSD_LObj, light)
#define SHADOW_OBJECT(shadow) (*GC_PTR_CAST(PTR(ShadowObject), GC_ADDRESS_OF((shadow)->hsd_shadow)))

// Whether the light has a shadow in use.
static inline u8 CLight_HasShadow(PTR(CLight) self)
{
    u8 has_shadow = 0;

    if (GC_FALLS_THROUGH(self->shadow.hsd_shadow != NULL) && GC_FALLS_THROUGH(self->shadow.in_use != 0))
        has_shadow = 1;
    return has_shadow;
}

// Says whether the shadow is drawn.
static inline void CShadow_SetInUse(PTR(CShadow) self, s32 in_use)
{
    PTR(ShadowObject) shadow = SHADOW_OBJECT(self);

    self->in_use = in_use;
    HSD_ShadowSetActive(shadow, in_use);
}

// Gives its state back to the HSD light object it was made from, if any, which it no longer holds, then releases its
// shadow.
void CLight_Detach(PTR(CLight) self)
{
    if (GC_FALLS_THROUGH(self->source != NULL)) {
        *self->source = *LIGHT_OBJECT(self);
        HSD_ObjUnref(GC_PTR_CAST(HSD_Obj, self->source));
        self->source = NULL;
    }
    if (GC_FALLS_THROUGH(CLight_HasShadow(self))) {
        CShadow_SetInUse(GC_ADDRESS_OF(self->shadow), 0);
        CShadow_Release(GC_ADDRESS_OF(self->shadow));
    }
}

// Puts a position of the light at the origin, without animation nor constraint. `wobj` is read at each access.
#define RESET_POSITION(wobj)                                                                                           \
    (wobj)->flags = 0;                                                                                                 \
    (wobj)->pos.x = (wobj)->pos.y = (wobj)->pos.z = 0.0f;                                                              \
    (wobj)->aobj = NULL;                                                                                               \
    (wobj)->robj = NULL

// Makes a light of its own (from no other HSD object): its type and LOBJ_SPECULAR come from `flags`; it is white, black
// if ambient. `makes_shadow`: not zero to give it a shadow, unless it is ambient.
void CLight_Init(PTR(CLight) self, u32 flags, s32 makes_shadow)
{
    u32 specular = flags & LOBJ_SPECULAR;

    self->source = NULL;
    LIGHT_OBJECT(self)->flags = 0;
    switch (GC_PATH_SWITCH(flags & LOBJ_TYPE_MASK, light_type_path)) {
    case LOBJ_AMBIENT:
        HSD_LObjSetFlags(LIGHT_OBJECT(self), LOBJ_DIFFUSE | LOBJ_AMBIENT);
        self->color_a.color.Set(0, 0, 0, 255);
        HSD_LObjSetColor(LIGHT_OBJECT(self), self->color_a.color);
        break;
    case LOBJ_INFINITE:
        HSD_LObjSetFlags(LIGHT_OBJECT(self), LOBJ_DIFFUSE | LOBJ_INFINITE);
        self->color_a.color.Set(255, 255, 255, 255);
        HSD_LObjSetColor(LIGHT_OBJECT(self), self->color_a.color);
        break;
    case LOBJ_POINT:
        HSD_LObjSetFlags(LIGHT_OBJECT(self), LOBJ_DIFFUSE | LOBJ_POINT);
        self->color_a.color.Set(255, 255, 255, 255);
        HSD_LObjSetColor(LIGHT_OBJECT(self), self->color_a.color);
        HSD_LObjSetDistAttn(LIGHT_OBJECT(self), 10000.0f, 0.99f, ATTENUATION_FUNCTION);
        break;
    case LOBJ_SPOT:
        HSD_LObjSetFlags(LIGHT_OBJECT(self), LOBJ_DIFFUSE | LOBJ_SPOT);
        self->color_a.color.Set(255, 255, 255, 255);
        HSD_LObjSetColor(LIGHT_OBJECT(self), self->color_a.color);
        HSD_LObjSetDistAttn(LIGHT_OBJECT(self), 10000.0f, 0.99f, ATTENUATION_FUNCTION);
        HSD_LObjSetSpot(LIGHT_OBJECT(self), 29.999956f, ATTENUATION_FUNCTION);
        break;
    }
    if (GC_FALLS_THROUGH(specular != 0)) {
        GXColor color = LIGHT_OBJECT(self)->color;

        HSD_LObjSetFlags(LIGHT_OBJECT(self), LOBJ_SPECULAR);
        self->color_b.color.Set(color.r, color.g, color.b, color.a);
    }

    LIGHT_OBJECT(self)->position = GC_PTR_CAST(HSD_WObj, GC_ADDRESS_OF(self->position_object[0]));
    LIGHT_OBJECT(self)->interest = GC_PTR_CAST(HSD_WObj, GC_ADDRESS_OF(self->interest_object[0]));
    RESET_POSITION(LIGHT_OBJECT(self)->position);
    RESET_POSITION(LIGHT_OBJECT(self)->interest);
    self->word_158 = 0;

    if (GC_FALLS_THROUGH(makes_shadow != 0)
        && GC_FALLS_THROUGH((LIGHT_OBJECT(self)->flags & LOBJ_TYPE_MASK) != LOBJ_AMBIENT)) {
        GC_CALL(CShadow_Init)(GC_ADDRESS_OF(self->shadow), LIGHT_OBJECT(self));
        CShadow_SetInUse(GC_ADDRESS_OF(self->shadow), 1);
    }
}

// Makes the shadow cover one more rectangle, placed around `position`.
void CShadow_AddRect(PTR(CShadow) self, PTR(const Vec) position, f32 top, f32 bottom, f32 left, f32 right)
{
    HSD_ViewingRectAddRect(GC_ADDRESS_OF(self->viewing_rect[0]), position, top, bottom, left, right);
}

// Inline function of the original's shadow.h: says which light makes the shadow.
static inline void HSD_ShadowSetLight(PTR(ShadowObject) shadow, PTR(HSD_LObj) light)
{
    if (GC_FALLS_THROUGH(shadow == NULL))
        __assert(GC_TEXT(clight_file_shadow_h, "shadow.h"), 118, GC_TEXT(clight_shadow, "shadow"));
    shadow->light = light;
}

// Makes the shadow of a light, not in use yet: an image of 640 x 480 drawn from a camera without perspective if the
// light is infinitely far. An ambient light has none.
void CShadow_Init(PTR(CShadow) self, PTR(HSD_LObj) light)
{
    u32 type = light->flags & LOBJ_TYPE_MASK;

    if (GC_FALLS_THROUGH(type != LOBJ_AMBIENT)) {
        if (GC_FALLS_THROUGH(self->hsd_shadow == NULL))
            SHADOW_OBJECT(self) = HSD_ShadowAlloc();
        HSD_ShadowSetLight(SHADOW_OBJECT(self), light);
        switch (GC_PATH_SWITCH(type, shadow_type_path)) {
        case LOBJ_INFINITE:
            HSD_CObjSetProjectionType(SHADOW_OBJECT(self)->view, PROJ_ORTHO);
            break;
        case LOBJ_POINT:
        case LOBJ_SPOT:
            HSD_CObjSetProjectionType(SHADOW_OBJECT(self)->view, PROJ_FRUSTUM);
            break;
        }
        HSD_ShadowSetSize(SHADOW_OBJECT(self), 640, 480);
        HSD_CObjSetNear(SHADOW_OBJECT(self)->view, 0.1f);
        HSD_CObjSetFar(SHADOW_OBJECT(self)->view, 1000.0f);
        self->in_use = 0;
        self->byte_1f0 = 0x80;
    }
}
