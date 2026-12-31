// A controller as the game reads it once a frame (game/system/cpad.cpp): CPadOne copies its state from the HSD
// library, finds the buttons pressed since the update before and repeats the directions that stay held.
//
// One source for two compilers (runtime/core/decomp/gcsrc.h); clang compiles it through cpad_exports.cpp. Names: see
// cpad.h; method names say what the methods do [hypothesis]; HSD_PadGameStatus: see sysdolphin/baselib/controller.c.
// Function order: the original's. Written from the disassembly of both versions.
#include "decomp/gcsrc.h"
#include "cpad.h"

// Buttons (sysdolphin/baselib/controller.h): the direction buttons, the directions of the stick and of the C stick.
enum {
    PAD_BUTTON_LEFT = 0x1,
    PAD_BUTTON_RIGHT = 0x2,
    PAD_BUTTON_DOWN = 0x4,
    PAD_BUTTON_UP = 0x8,
    PAD_STICK_UP = 0x10000,
    PAD_STICK_DOWN = 0x20000,
    PAD_STICK_LEFT = 0x40000,
    PAD_STICK_RIGHT = 0x80000,
    PAD_SUB_STICK_UP = 0x100000,
    PAD_SUB_STICK_DOWN = 0x200000,
    PAD_SUB_STICK_LEFT = 0x400000,
    PAD_SUB_STICK_RIGHT = 0x800000
};

// Frames before a held direction repeats: the first time, then the next ones.
enum { FIRST_REPEAT_DELAY = 24, NEXT_REPEAT_DELAY = 6 };

#if GC_ORIGINAL_COMPILER
extern "C" {
extern PadStatus HSD_PadGameStatus[4];
void CPadOne_Update(CPadOne* self, s32 frames);
void CPadOne_Reset(CPadOne* self);
void CPadOne_Init(CPadOne* self, u8 port);
}

// The buttons of each repeated direction, whichever way it is given (the game's own copy under clang).
#define REPEATED_DIRECTIONS                                                                                            \
    {                                                                                                                  \
        PAD_STICK_UP | PAD_SUB_STICK_UP | PAD_BUTTON_UP, PAD_STICK_DOWN | PAD_SUB_STICK_DOWN | PAD_BUTTON_DOWN,        \
            PAD_STICK_LEFT | PAD_SUB_STICK_LEFT | PAD_BUTTON_LEFT,                                                     \
            PAD_STICK_RIGHT | PAD_SUB_STICK_RIGHT | PAD_BUTTON_RIGHT                                                   \
    }
// The branch of the loop on the directions, which the original compiler unrolled by 2 (marked by the companion).
#define UNROLLED_TURN_PATH(i) ((void)0)
#endif

// Reads the controller: the buttons held, pressed and repeated (`frames`: the frames gone since the update before),
// then the sticks and the analog buttons.
void CPadOne_Update(PTR(CPadOne) self, s32 frames)
{
    s32 i;

    self->held = self->held_merged = HSD_PadGameStatus[self->port].button;
    if (GC_FALLS_THROUGH(self->held & (PAD_STICK_UP | PAD_SUB_STICK_UP)))
        self->held_merged |= PAD_BUTTON_UP;
    if (GC_FALLS_THROUGH(self->held & (PAD_STICK_DOWN | PAD_SUB_STICK_DOWN)))
        self->held_merged |= PAD_BUTTON_DOWN;
    if (GC_FALLS_THROUGH(self->held & (PAD_STICK_LEFT | PAD_SUB_STICK_LEFT)))
        self->held_merged |= PAD_BUTTON_LEFT;
    if (GC_FALLS_THROUGH(self->held & (PAD_STICK_RIGHT | PAD_SUB_STICK_RIGHT)))
        self->held_merged |= PAD_BUTTON_RIGHT;

    self->pressed = self->repeated = (self->held ^ self->last_held) & ~self->last_held;
    self->pressed_merged = self->repeated_merged =
        (self->held_merged ^ self->last_held_merged) & ~self->last_held_merged;

    u32 directions[REPEATED_DIRECTION_COUNT] = REPEATED_DIRECTIONS;
    for (i = 0; i < REPEATED_DIRECTION_COUNT; i++) {
        if (GC_FALLS_THROUGH((self->held | self->held_merged) & directions[i])) {
            if (GC_FALLS_THROUGH((self->repeat_delay[i] -= frames) <= 0)) {
                if (GC_FALLS_THROUGH(self->held & directions[i]))
                    self->repeated |= self->held & directions[i];
                if (GC_FALLS_THROUGH(self->held_merged & directions[i]))
                    self->repeated_merged |= self->held_merged & directions[i];
                self->repeat_delay[i] = NEXT_REPEAT_DELAY;
            }
        } else {
            self->repeat_delay[i] = FIRST_REPEAT_DELAY;
        }
        UNROLLED_TURN_PATH(i);
    }

    self->stick_x = HSD_PadGameStatus[self->port].normal_stick_x;
    self->stick_y = HSD_PadGameStatus[self->port].normal_stick_y;
    self->sub_stick_x = HSD_PadGameStatus[self->port].normal_sub_stick_x;
    self->sub_stick_y = HSD_PadGameStatus[self->port].normal_sub_stick_y;
    self->analog_l = HSD_PadGameStatus[self->port].normal_analog_l;
    self->analog_r = HSD_PadGameStatus[self->port].normal_analog_r;
    self->can_rumble = HSD_PadGameStatus[self->port].can_rumble;
    self->last_held = self->held;
    self->last_held_merged = self->held_merged;
}

// Forgets the buttons and puts the sticks at rest.
void CPadOne_Reset(PTR(CPadOne) self)
{
    self->held = self->held_merged = 0;
    self->last_held = self->last_held_merged = 0;
    self->pressed = self->pressed_merged = self->repeated = self->repeated_merged = 0;
    for (s32 i = 0; i < REPEATED_DIRECTION_COUNT; i++) // unrolled in the original: no branch
        self->repeat_delay[i] = FIRST_REPEAT_DELAY;
    self->stick_x = self->stick_y = 0.0f;
    self->sub_stick_x = self->sub_stick_y = 0.0f;
    self->analog_l = self->analog_r = 0.0f;
}

// Gives the controller its number; nothing is held.
void CPadOne_Init(PTR(CPadOne) self, u8 port)
{
    self->port = port;
    self->can_rumble = 0;
    GC_VIRTUAL_CALL(self, Reset)();
}
