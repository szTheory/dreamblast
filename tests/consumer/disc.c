/* Installed public-SDK consumer for the host disc unit: opens the .gdi named on the command line,
 * boots and attaches it with one dbdisc_attach call under the disc profile (the control build,
 * compiled with DISC_CONSUMER_OMIT_ATTACH, boots without attaching a reader), runs the guest once and prints the drained serial bytes as one
 * serial_hex= line. A refusal prints its name on stderr and exits 3, a stop other than program
 * return exits 4 and any other failure exits 5. */
#include <dreamblast/dreamblast.h>
#include <dreamblast/dreamblast_disc.h> /* the documented spelling */
#include <dreamblast_disc.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int refused(dbdisc_reason reason) {
    (void)fprintf(stderr, "%s\n", dbdisc_reason_name(reason));
    return 3;
}

static int run_disc(dbdisc_image *image, db_machine *machine) {
    dbdisc_boot_info info;
    memset(&info, 0, sizeof(info));
#ifdef DISC_CONSUMER_OMIT_ATTACH
    const dbdisc_status booted = dbdisc_boot(dbdisc_read_sector, image, machine, &info);
#else
    const dbdisc_status booted = dbdisc_attach(image, machine, NULL, NULL, &info);
#endif
    if (booted == DBDISC_REFUSED) return refused(info.reason);
    if (booted != DBDISC_OK) return 5;
    db_run_result result;
    if (db_run(machine, DB_MAX_BUDGET, &result) != DB_OK) return 5;
    if (result.stop != DB_STOP_PROGRAM_RETURN) return 4;
    uint8_t serial[DB_SERIAL_CAPACITY];
    db_serial_snapshot drained;
    if (db_drain_serial(machine, serial, sizeof(serial), &drained) != DB_OK) return 5;
    (void)fputs("serial_hex=", stdout);
    for (uint32_t i = 0U; i < drained.copied; ++i) (void)printf("%02x", (unsigned)serial[i]);
    (void)fputc('\n', stdout);
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2) return 5;
    dbdisc_image image;
    dbdisc_reason reason = DBDISC_NONE;
    const dbdisc_status opened = dbdisc_open(argv[1], &image, &reason);
    if (opened == DBDISC_REFUSED) return refused(reason);
    if (opened != DBDISC_OK) return 5;
    db_machine *machine = NULL;
    int code = 5;
    if (db_create(DB_DISC_PROFILE_ID, &machine) == DB_OK) code = run_disc(&image, machine);
    db_destroy(machine);
    dbdisc_close(&image);
    return code;
}
