/* HSD particle display (sysdolphin, psdisptev.c): GX values of the unit (Dolphin SDK GXEnum.h names), shared by
 * psdisptev.c and its clang companion psdisptev_exports.cpp. */
#ifndef HSD_PSDISPTEV_H
#define HSD_PSDISPTEV_H

#include "decomp/gcsrc.h"

enum { GX_TEVSTAGE0 = 0, GX_TEVSTAGE1 = 1, GX_TEVSTAGE2 = 2 };
enum { GX_TEXCOORD0 = 0, GX_TEXMAP0 = 0, GX_COLOR0A0 = 4 };
enum { GX_TEV_ADD = 0, GX_TB_ZERO = 0, GX_CS_SCALE_1 = 0, GX_TRUE = 1, GX_TEVPREV = 0 };
enum { GX_TEV_SWAP0 = 0 };

#endif /* HSD_PSDISPTEV_H */
