// Types of game/system/cobj.cpp: joints that turn to an angle, scenes of an archive, triangles read through a matrix.
//
// One header for two compilers, as game.h, whose rules hold here too: CXObj, CXObjIntp, CJArchive and CObjVec (game.h)
// are the game's names (RTTI), the names below are [hypothesis] except HSD's. Written from the disassembly of both
// versions; the layouts are the same in US and PAL.
#ifndef GAME_SYSTEM_COBJ_H
#define GAME_SYSTEM_COBJ_H

#include "cfile.h"
#include "../game.h"

// Which rotation of a joint is changed.
enum { JOINT_TURN_X = 0x40, JOINT_TURN_Y = 0x80, JOINT_TURN_Z = 0x100 };

// A joint of an object that turns to an angle around one axis (0x1C bytes).
struct JointTurn {
    BE(s16) state; // 0: stopped; positive while the joint turns, made negative when it gets there (2: becomes 0)
    BE(u16) kind;  // JOINT_TURN_*
    BE(f32) angle;
    BE(f32) target_angle;
    BE(f32) step; // the angle of one frame
    PTR(CXObjIntp) object;
    PTR(HSD_JObj) jobj;
    PTR(CXObj) watched; // an object the joint follows, or null
};

// A vector that goes to a target at its own speed for each component: each group of vectors of a CXObj.
struct MovingVec {
    CObjVec value;
    CVec target;
    CVec speed;
};

// Display object, its material and its polygons (sysdolphin/baselib/dobj.h).
struct HSD_MObj;
struct HSD_PObj;
struct HSD_DObj {
    BE(u8) fields_not_used_here[4];
    PTR(HSD_DObj) next;
    PTR(HSD_MObj) mobj;
    PTR(HSD_PObj) pobj;
};

// The joints of an animation, in the same tree as the ones they move.
struct HSD_AnimJoint {
    PTR(HSD_AnimJoint) child;
    PTR(HSD_AnimJoint) next;
};

// A scene of an archive. A camera, a light and a fog are given the same way: a description, and a list of animations
// that ends with a null pointer.
struct SceneModel {
    PTR(HSD_Joint) joint;
    PTR(PTR(HSD_AnimJoint)) joint_animations;
    PTR(PTR(HSD_MatAnimJoint)) material_animations;
    PTR(PTR(HSD_ShapeAnimJoint)) shape_animations;
};
struct SceneObject {
    PTR(BE(u8)) description;
    PTR(PTR(BE(u8))) animations;
};
struct Scene {
    PTR(PTR(SceneModel)) models;
    PTR(SceneObject) camera;
    PTR(PTR(SceneObject)) lights;
    PTR(SceneObject) fog;
};

// Description of a class of materials (HSD_MObjInfo, 0x54 bytes, sysdolphin/baselib/mobj.h), and an object of the
// class x_cobj, a material with 8 more bytes.
struct HSD_ClassInfo;
struct HSD_MObjInfo {
    GC_FUNCTION_POINTER(void, info_init, (void));
    BE(u8) fields_not_used_here[0x44 - 4];
    GC_FUNCTION_POINTER(void, make_texp, (void)); // only stored here
    BE(u8) fields_not_used_here_b[0x54 - 0x48];
};
struct XCObj {
    BE(u8) fields_not_used_here[0x28];
};

// A triangle: its three vertices, and the matrix that places them, or null (at least 0x18 bytes).
struct TriangleRef {
    PTR(Vec) vertices[3];
    BE(u8) fields_not_used_here[0x14 - 0xC];
    PTR(Mtx34) matrix;
};

#endif
