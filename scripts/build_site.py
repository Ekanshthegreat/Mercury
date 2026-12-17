#!/usr/bin/env python3
"""Package the project site, existing reports, and source-derived handbook."""
import argparse
import csv
import json
import shutil
from pathlib import Path
from build_docs import build as build_docs
from book_illustration import draw_book
from report import render

ROOT = Path(__file__).resolve().parents[1]


def build(out):
    out.mkdir(parents=True, exist_ok=True)
    for name in ['index.html', 'site.css', 'mark.svg']:
        shutil.copyfile(ROOT / 'website' / name, out / name)
    reference = ROOT / 'examples/reference'
    config = json.loads((reference / 'manifest.json').read_text())['regimes']['baseline']
    with (reference / 'summary.csv').open(newline='') as source:
        data = {(r['regime'], r['policy']): r for r in csv.DictReader(source)}
    runs, = {int(row['runs']) for row in data.values()}
    rows = []
    for key, label in [('aggressive', 'Immediate'), ('twap', 'TWAP'), ('pov', 'Volume'),
                       ('adaptive', 'Adaptive'), ('passive', 'Passive')]:
        cells = []
        for regime in ('baseline', 'selected'):
            row = data[regime, key]
            cost = float(row['mean_ticks'])
            cells.append(f'<td>{cost:.2f}</td><td>{float(row["mean_fill_rate"]):.1%}</td>')
        rows.append(f'<tr><th scope="row">{label}</th>{"".join(cells)}</tr>')
    (out / 'book.svg').write_text(draw_book(config))
    index = (out / 'index.html').read_text()
    fill = float(data['baseline', 'passive']['mean_fill_rate'])
    for name, value in [('ROWS', ''.join(rows)),
                        ('RUN_COUNT', str(runs)), ('FILL', f'{fill:.1%}')]:
        index = index.replace(f'<!-- {name} -->', value)
    (out / 'index.html').write_text(index)
    shutil.copytree(reference, out / 'lab', dirs_exist_ok=True)
    report = render(out / 'lab').read_text()

    def linked_report(prefix):
        start = '<nav aria-label="Project documentation">'
        return report.replace(start, start + f'[<a href="{prefix}">Mercury</a>] '
                              f'[<a href="{prefix}docs/">Manual</a>] ', 1).replace(
            'https://github.com/Ekanshthegreat/Mercury/blob/main/docs/EXPERIMENTS.md',
            prefix + 'docs/experiments.html').replace(
            'https://github.com/Ekanshthegreat/Mercury/blob/main/docs/TAPES.md',
            prefix + 'docs/tapes.html')

    for name in ('index.html', 'report.html'):
        (out / 'lab' / name).write_text(linked_report('../'))
    # Preserve existing public report and raw-data URLs bookmarked before the redesign.
    for source in reference.iterdir():
        if source.is_file(): shutil.copyfile(source, out / source.name)
        elif source.is_dir(): shutil.copytree(source, out / source.name, dirs_exist_ok=True)
    (out / 'report.html').write_text(linked_report('./'))
    build_docs(out / 'docs')
    (out / '.nojekyll').touch()
    print(f'Mercury website ready at {out}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--out', type=Path, required=True)
    build(parser.parse_args().out)
