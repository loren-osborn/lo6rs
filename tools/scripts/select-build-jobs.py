"""Conservative initial MSVC Release CI parallelism experiment.

Input is a runner snapshot, not a guarantee of future memory availability.
Keep the established two-job baseline unless the runner has four logical
processors and at least 12 GiB of available physical memory. Never select
more than three build jobs, even on a larger runner. The caller retains
its baseline if resource detection fails.
"""
import argparse


MIN_AVAILABLE_KIB = 12 * 1024 * 1024


def select_jobs(processors, available_kib):
    """Return the main-build job cap for a valid positive resource snapshot."""
    if processors <= 0 or available_kib < 0:
        raise ValueError('invalid runner resource snapshot')
    if processors >= 4 and available_kib >= MIN_AVAILABLE_KIB:
        return 3
    return 2


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--processors', type=int, required=True)
    parser.add_argument('--available-kib', type=int, required=True)
    args = parser.parse_args()
    try:
        print(select_jobs(args.processors, args.available_kib))
    except ValueError as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
