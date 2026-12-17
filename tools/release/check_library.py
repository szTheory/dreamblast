#!/usr/bin/env python3
"""Check the SDK tarball of a finished release asset directory: the bytes that get published.

Runs the package lane's library check on that tarball: member set and modes, the glibc gate, and a freshly
generated disc booted with the extracted command and with a consumer built against the unpacked SDK. Needs the
release image tools (cmake, a C compiler, binutils), so the release workflow runs it through container.sh.

Exit status: 0 passed, 1 failed, 2 usage.
"""
import argparse
from pathlib import Path
import runpy
import sys
import tempfile

LANE = Path(__file__).resolve().parents[1] / 'check_package.py'


def main(argv=None):
    parser = argparse.ArgumentParser(description='Release SDK tarball check.')
    parser.add_argument('--assets', type=Path, required=True, help='release asset directory')
    parser.add_argument('--timeout', type=int, default=300, help='seconds per child process')
    options = parser.parse_args(argv)
    lane = runpy.run_path(str(LANE))
    stages = []
    try:
        with tempfile.TemporaryDirectory(prefix='dreamblast-library-') as work:
            lane['verify_library_bundle'](options.assets.resolve(), Path(work).resolve(), options.timeout, stages)
    except lane['DriverError'] as error:
        print('check_library: failed: %s' % lane['sanitize'](error))
        return 1
    print('check_library: passed: %s booted by its command and by a consumer' % lane['LIBRARY_ARTIFACT'])
    return 0


if __name__ == '__main__':
    sys.exit(main())
