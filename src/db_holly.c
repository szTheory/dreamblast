#include "db_internal.h"

#include <string.h>

/* Holly interrupt status and the declared progressive SPG schedule for the video profile: integer arithmetic only, one
 * retired instruction is one iclk (200 MHz) and one pixel is 27 MHz, so an event pixel p falls at the anchor plus the
 * ceiling of p * 200 / 27. Register index: ISTNRM, ISTEXT, ISTERR, IML2, IML4, IML6 NRM, SPG_VBLANK_INT, SPG_LOAD, STATUS. */

/* The first nine words keep their meaning for the video profile; the boot profile appends the six
 * EXT/ERR level masks after them. */
static const uint32_t holly_words[15] = {
    UINT32_C(0xa05f6900), UINT32_C(0xa05f6904), UINT32_C(0xa05f6908), UINT32_C(0xa05f6910), UINT32_C(0xa05f6920),
    UINT32_C(0xa05f6930), UINT32_C(0xa05f80cc), UINT32_C(0xa05f80d8), UINT32_C(0xa05f810c), UINT32_C(0xa05f6914),
    UINT32_C(0xa05f6918), UINT32_C(0xa05f6924), UINT32_C(0xa05f6928), UINT32_C(0xa05f6934), UINT32_C(0xa05f6938)};

int holly_register(const db_machine *machine, uint32_t address) {
    const int words = machine->boot != 0U ? 15 : 9;
    for (int i = 0; i < words; ++i)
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
    if (machine->boot != 0U) {
        const uint32_t nrm = h->ist, ext = h->ist_ext, err = h->ist_err;
        return ((nrm & h->iml[2]) | (ext & h->iml_ext[2]) | (err & h->iml_err[2])) != 0U ? 6 :
            ((nrm & h->iml[1]) | (ext & h->iml_ext[1]) | (err & h->iml_err[1])) != 0U ? 4 :
            ((nrm & h->iml[0]) | (ext & h->iml_ext[0]) | (err & h->iml_err[0])) != 0U ? 2 : 0;
    }
    return (h->ist & h->iml[2]) != 0U ? 6 : (h->ist & h->iml[1]) != 0U ? 4 : (h->ist & h->iml[0]) != 0U ? 2 : 0;
}

/* A status bit that is also unmasked keeps the request asserted (wake 0, retested every step); otherwise the wake is the
 * earlier of the two next events while the SPG runs. */
void holly_refresh(db_machine *machine) {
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
    if (machine->boot != 0U) {
        if (index == 0) return h->ist;
        if (index == 1) return h->ist_ext;
        if (index == 2) return h->ist_err;
        if (index >= 3 && index < 6) return h->iml[index - 3];
        if (index >= 9 && index < 15)
            return (index & 1) != 0 ? h->iml_ext[(index - 9) / 2] : h->iml_err[(index - 10) / 2];
    }
    return index == 0 ? h->ist : index < 3 ? 0U : index < 6 ? h->iml[index - 3] : index == 6 ? h->vint :
        index == 7 ? h->load : spg_line(machine, machine->state.retired);
}

/* Accepts or refuses an SPG register value before anything changes: fields sit in bits 9..0 and 25..16, a running SPG takes
 * only its own value again; a LOAD must hold both programmed lines. Video pins progressive 524, boot takes the BIOS timing. */
static int spg_accept(const db_holly *h, int boot, int index, uint32_t value) {
    if (h->running != 0U) return value == (index == 6 ? h->vint : h->load);
    if ((value & ~UINT32_C(0x03ff03ff)) != 0U) return 0;
    if (index == 6) return 1;
    const uint32_t vcount = (value >> 16U) & 0x3ffU;
    return (boot != 0 || vcount == 524U) && (h->vint & 0x3ffU) <= vcount && ((h->vint >> 16U) & 0x3ffU) <= vcount;
}

/* Validates, then mutates; returns 0 for an unsupported value with nothing changed. The first LOAD starts the SPG with the
 * anchor at retired + 1 (the timer's convention). */
int holly_write(db_machine *machine, int index, uint32_t value) {
    db_holly *h = &machine->holly;
    if (index == 7 && h->running == 0U && machine->boot == 0U && (machine->pvr_fb_cfg_1 & UINT32_C(0x00800000)) == 0U) return 0;
    if (index == 8 || (index >= 3 && index < 6 && machine->boot == 0U && (value & ~UINT32_C(0x18)) != 0U) ||
        (index >= 6 && index < 9 && !spg_accept(h, machine->boot != 0 ? 1 : 0, index, value))) return 0;
    if (index == 0) h->ist &= ~value;
    else if (machine->boot != 0U && index >= 1 && index <= 2) (index == 2 ? &h->ist_err : &h->ist_ext)[0] &= ~value;
    else if (index >= 3 && index < 6) h->iml[index - 3] = value;
    else if (machine->boot != 0U && index >= 9 && index < 15) {
        if ((index & 1) != 0) h->iml_ext[(index - 9) / 2] = value;
        else h->iml_err[(index - 10) / 2] = value;
    }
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
