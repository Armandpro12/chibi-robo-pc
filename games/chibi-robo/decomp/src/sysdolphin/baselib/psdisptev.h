/* HSD particle display (sysdolphin, psdisptev.c): GX values of the unit (Dolphin SDK GXEnum.h names), shared by
 * psdisptev.c and its clang companion psdisptev_exports.cpp. */
#ifndef HSD_PSDISPTEV_H
#define HSD_PSDISPTEV_H

#include "decomp/gcsrc.h"
#include "psdisp.h"

/* Flag of HSD_Particle.kind beside those of psdisp.h [hypothesis on the name, from the effect here: the set-up reads a
 * texture]. */
#define PARTICLE_TEXTURED 0x400
/* The flags that choose a TEV set-up. */
#define PARTICLE_TEV_SETUP_MASK (PARTICLE_LIT | PARTICLE_NO_PRIMARY_REGISTER | PARTICLE_TEXTURED | PARTICLE_TWO_COLORS)

enum { GX_TEVSTAGE0 = 0, GX_TEVSTAGE1 = 1, GX_TEVSTAGE2 = 2 };
enum { GX_TEXCOORD0 = 0, GX_TEXMAP0 = 0, GX_COLOR0A0 = 4 };
enum { GX_TEV_ADD = 0, GX_TB_ZERO = 0, GX_CS_SCALE_1 = 0, GX_TRUE = 1, GX_TEVPREV = 0 };
enum { GX_TEV_SWAP0 = 0 };
enum { GX_MODULATE = 0, GX_TEXCOORD_NULL = 0xFF, GX_TEXMAP_NULL = 0xFF };
enum { GX_CC_CPREV = 0, GX_CC_C0 = 2, GX_CC_C1 = 4, GX_CC_C2 = 6, GX_CC_TEXC = 8, GX_CC_RASC = 10, GX_CC_ZERO = 15 };
enum { GX_CA_APREV = 0, GX_CA_A0 = 1, GX_CA_A1 = 2, GX_CA_A2 = 3, GX_CA_TEXA = 4, GX_CA_RASA = 5, GX_CA_ZERO = 7 };

#endif /* HSD_PSDISPTEV_H */
