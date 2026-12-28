#ifndef DREAMBLAST_DISC_INTERNAL_H
#define DREAMBLAST_DISC_INTERNAL_H
#include "dreamblast_disc.h"
/* Unit-internal test seam, never installed or exported: dbdisc_boot with the one allocation made
 * through allocate (the calloc signature). A NULL allocate is INVALID_ARGUMENT; it must return NULL
 * or memory that free accepts. */
typedef void *(*dbdisc_allocator)(size_t count, size_t size);
dbdisc_status dbdisc_boot_alloc(db_sector_read read, void *context, db_machine *machine,
                                dbdisc_boot_info *info, dbdisc_allocator allocate);
#endif
