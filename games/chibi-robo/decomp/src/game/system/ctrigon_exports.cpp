// Clang companion of ctrigon.cpp (the size of a display list's vertex): compiles the unit inside a namespace, then
// exports its function to the gateway (same pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_ctrigon {

#include "ctrigon.h"

static_assert(sizeof(HSD_VtxDescList) == 0x18 && offsetof(HSD_VtxDescList, attr_type) == 4 &&
                  offsetof(HSD_VtxDescList, comp_type) == 0xC,
              "guest layout of HSD_VtxDescList");

// The branches of the original's comparisons on the format of a colour given directly.
static s32 color_format_path(s32 format) {
    if (GC_TAKEN(format == GX_RGBA4))
        return format;
    if (GC_TAKEN(format >= GX_RGBA4)) {
        if (!GC_TAKEN(format == GX_RGBA8))
            GC_TAKEN(format >= GX_RGBA8);
        return format;
    }
    if (GC_TAKEN(format == GX_RGB8))
        return format;
    if (GC_TAKEN(format >= GX_RGB8))
        return format;
    GC_TAKEN(format >= GX_RGB565);
    return format;
}

#include "ctrigon.cpp"

} // namespace game_ctrigon

GC_DECOMP_EXPORT(vtx_desc_get_vertex_size, game_ctrigon::VtxDesc_GetVertexSize, gc::abi::flag_path_marked);
