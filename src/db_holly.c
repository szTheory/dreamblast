#include "db_internal.h"

#include <string.h>

/* Holly interrupt status and the declared progressive SPG schedule for the video profile: integer arithmetic only, one
 * retired instruction is one iclk (200 MHz) and one pixel is 27 MHz, so an event pixel p falls at the anchor plus the
 * ceiling of p * 200 / 27. Register index: ISTNRM, ISTEXT, ISTERR, IML2, IML4, IML6 NRM, SPG_VBLANK_INT, SPG_LOAD, STATUS. */

static const uint32_t holly_words[9] = {
    UINT32_C(0xa05f6900), UINT32_C(0xa05f6904), UINT32_C(0xa05f6908), UINT32_C(0xa05f6910), UINT32_C(0xa05f6920),
    UINT32_C(0xa05f6930), UINT32_C(0xa05f80cc), UINT32_C(0xa05f80d8), UINT32_C(0xa05f810c)};

int holly_register(uint32_t address) {
    for (int i = 0; i < 9; ++i)
        if (address == holly_words[i]) return i;
    return -1;
}

/* Event time of a pixel index; UINT64_MAX when the arithmetic would pass 64 bits (the event is then disarmed). */
static uint64_t spg_time(uint64_t anchor, uint64_t pixels) {
    if (pixels > (UINT64_MAX - 26U) / 200U) return UINT64_MAX;
    const uint64_t span = (pixels * 200U + 26U) / 27U;
    return span > UINT64_MAX - anchor ? UINT64_MAX : anchor + span;
}

/* STATUS line: floor(floor((r - anchor) * 27 / 200) / (hcount + 1)) mod (vcount + 1); zero before the SPG runs. */
static uint32_t spg_line(const db_machine *machine, uint64_t retired) {
    const db_holly *h = &machine->holly;
    if (h->running == 0U || retired <= h->anchor) return 0U;
    const uint64_t d = retired - h->anchor;
    return (uint32_t)(((d / 200U * 27U + d % 200U * 27U / 200U) / ((h->load & 0x3ffU) + 1U)) % (((h->load >> 16U) & 0x3ffU) + 1U));
}

int holly_level(const db_machine *machine) {
    const db_holly *h = &machine->holly;
    return (h->ist & h->iml[2]) != 0U ? 6 : (h->ist & h->iml[1]) != 0U ? 4 : (h->ist & h->iml[0]) != 0U ? 2 : 0;
}

/* A status bit that is also unmasked keeps the request asserted (wake 0, retested every step); otherwise the wake is the
 * earlier of the two next events while the SPG runs. */
static void holly_refresh(db_machine *machine) {
    db_holly *h = &machine->holly;
    const uint64_t in_time = spg_time(h->anchor, h->pix[0]);
    const uint64_t out_time = spg_time(h->anchor, h->pix[1]);
    h->wake = holly_level(machine) != 0 ? 0U : h->running == 0U ? UINT64_MAX : in_time < out_time ? in_time : out_time;
}

/* Latches every event due at or before the retired count (a set bit absorbs the event) and advances one frame each. */
void holly_fire(db_machine *machine) {
    db_holly *h = &machine->holly;
    for (unsigned i = 0U; i < 2U && h->running != 0U; ++i) {
        for (uint64_t t = spg_time(h->anchor, h->pix[i]); t <= machine->state.retired && t != UINT64_MAX;
             t = spg_time(h->anchor, h->pix[i])) {
            h->ist |= UINT32_C(8) << i;
            h->pix[i] += h->frame;
        }
    }
    holly_refresh(machine);
}

uint32_t holly_read(const db_machine *machine, int index) {
    const db_holly *h = &machine->holly;
    return index == 0 ? h->ist : index < 3 ? 0U : index < 6 ? h->iml[index - 3] : index == 6 ? h->vint :
        index == 7 ? h->load : spg_line(machine, machine->state.retired);
}

/* Accepts or refuses an SPG register value before anything changes: fields sit in bits 9..0 and 25..16, a running SPG takes
 * only its own value again, and a LOAD must hold the progressive class (524 as the last line) and both programmed lines. */
static int spg_accept(const db_holly *h, int index, uint32_t value) {
    if (h->running != 0U) return value == (index == 6 ? h->vint : h->load);
    if ((value & ~UINT32_C(0x03ff03ff)) != 0U) return 0;
    if (index == 6) return 1;
    const uint32_t vcount = (value >> 16U) & 0x3ffU;
    return vcount == 524U && (h->vint & 0x3ffU) <= vcount && ((h->vint >> 16U) & 0x3ffU) <= vcount;
}

/* Validates, then mutates; returns 0 for an unsupported value with nothing changed. The first LOAD starts the SPG with the
 * anchor at retired + 1 (the timer's convention). */
int holly_write(db_machine *machine, int index, uint32_t value) {
    db_holly *h = &machine->holly;
    if (index == 7 && h->running == 0U && (machine->pvr_fb_cfg_1 & UINT32_C(0x00800000)) == 0U) return 0;
    if (index == 8 || (index >= 3 && index < 6 && (value & ~UINT32_C(0x18)) != 0U) || (index >= 6 && !spg_accept(h, index, value)))
        return 0;
    if (index == 0) h->ist &= ~value;
    else if (index >= 3 && index < 6) h->iml[index - 3] = value;
    else if (index == 6 && h->running == 0U) h->vint = value;
    else if (index == 7 && h->running == 0U) {
        const uint64_t columns = (uint64_t)(value & 0x3ffU) + 1U;
        h->load = value;
        h->running = 1U;
        h->anchor = machine->state.retired + 1U;
        h->pix[0] = (h->vint & 0x3ffU) * columns;
        h->pix[1] = ((h->vint >> 16U) & 0x3ffU) * columns;
        h->frame = columns * (uint64_t)(((value >> 16U) & 0x3ffU) + 1U);
    }
    holly_refresh(machine);
    return 1;
}

void holly_reset(db_machine *machine) {
    memset(&machine->holly, 0, sizeof(machine->holly));
    machine->holly.wake = UINT64_MAX;
}
