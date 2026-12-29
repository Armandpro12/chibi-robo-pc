/* HSD random numbers (sysdolphin, random.c): functions of the unit. Names: see random.c. */
#ifndef HSD_RANDOM_H
#define HSD_RANDOM_H

#include "decomp/gcsrc.h"

/* The generator: each number is the previous one times RANDOM_MULTIPLIER plus RANDOM_INCREMENT, on 32 bits; the high
 * half is the number given out. */
#define RANDOM_MULTIPLIER 0x343FD
#define RANDOM_INCREMENT 0x269EC3
#define RANDOM_OUTPUT_SHIFT 16

f32 HSD_Randf(void);
s32 HSD_Randi(s32 max);

#endif /* HSD_RANDOM_H */
