"""Compare proposed entries and cuts with a game's section map."""

import argparse
from pathlib import Path


def rows(path):
    for line in path.read_text().splitlines():
        fields = line.partition('#')[0].split()
        if fields:
            yield fields


def programs(directory):
    for row in rows(directory / 'splits.txt'):
        if len(row) == 4 and row[1].startswith('P'):
            yield int(row[2], 16), int(row[3], 16)


def symbols(directory, prefix=''):
    return {int(row[0], 16) for row in rows(directory / 'symbols.txt')
            if row[0].startswith('0x') and row[1].startswith(prefix)}


def compare_units(path, entries, cuts):
    starts = {int(field.split('=')[1], 16) for row in rows(path)
              for field in row[1:] if field.startswith(('P=', 'PSG='))}
    images = path.with_name('images.txt')
    image = next(row for row in rows(images) if Path(row[0]).stem == path.stem)
    ranges = [tuple(int(n, 16) for n in field.split('-'))
              for field in image[2:] if '=' not in field]
    outside = sum(not any(start <= addr < end for start, end in ranges) for addr in entries)
    print(f'{outside} of {len(entries)} entries fall outside the executable ranges')
    print(f'{len(cuts)} cuts include {len(cuts & starts)} of {len(starts)} P and PSG starts')


def compare(carve, config):
    entries = symbols(carve, 'fun_')
    proposed = set(programs(carve))
    cuts = {start for start, _ in proposed}
    if config.suffix == '.units':
        compare_units(config, entries, cuts)
        return
    sections = set(programs(config))
    if not sections:
        raise SystemExit(f'No P sections in {config}/splits.txt')
    named = {addr for addr in symbols(config)
             if any(start <= addr < end for start, end in sections)}
    known = {start for start, _ in sections}
    print(f'{len(entries)} entries include {len(entries & named)} of {len(named)} named P addresses')
    print(f'{len(cuts)} cuts include {len(cuts & known)} of {len(known)} P starts')
    print(f'{len(proposed & sections)} of {len(sections)} P sections match at both ends')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('carve', type=Path, help='output of kodachi carve -o')
    parser.add_argument('config', type=Path, help='directory with splits.txt and symbols.txt, or a .units file')
    args = parser.parse_args()
    compare(args.carve, args.config)
