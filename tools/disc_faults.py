"""One fault-to-reason table for the generated discs, shared by the boot suite and the harness.

The generator names a fault; the disc unit reports a reason. The two tables that
existed before this module agreed with each other and with the end-to-end matrix,
so the sweep derives its expected histogram from this one copy.
"""

# Fault name (a key of disc_image.FAULTS) -> the reason the disc unit reports.
REASONS = {
    'missing_file': 'track_file_unreadable',
    'bad_hardware_id': 'bad_hardware_id',
    'bad_boot_name': 'bad_boot_name',
    'empty_file': 'boot_file_empty',
    'large_file': 'boot_file_too_large',
    'gap_extent': 'sector_read',
    'bad_sector_mode': 'sector_read',
    'bad_volume_descriptor': 'bad_volume_descriptor',
}

# Inputs that are not generator faults but still refuse at open with a named reason.
EXTRA_INPUTS = {'empty-gdi': 'gdi_syntax', 'non-gdi': 'gdi_syntax'}
