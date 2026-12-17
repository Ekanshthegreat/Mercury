#!/usr/bin/env python3
"""Package the project site, existing reports, and source-derived handbook."""
import argparse
import csv
import json
import shutil
from pathlib import Path
from build_docs import build as build_docs
from book_illustration import draw_book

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
    rows, plot = [], []
    for key, label in [('aggressive', 'Immediate'), ('twap', 'TWAP'), ('pov', 'Volume'),
                       ('adaptive', 'Adaptive'), ('passive', 'Passive')]:
        cells, points = [], []
        for regime in ('baseline', 'selected'):
            row = data[regime, key]
            cost = float(row['mean_ticks'])
            if not -2 <= cost <= 8:
                raise ValueError('Update the figure scale for the new results')
            points.append((cost + 2) * 10)
            cells.append(f'<td>{cost:.2f}</td><td>{float(row["mean_fill_rate"]):.1%}</td>')
        rows.append(f'<tr><th scope="row">{label}</th>{"".join(cells)}</tr>')
        a, b = points
        plot.append(f'<div class="row">{label}<div class="track">'
                    f'<em style="left:{min(points)}%;width:{abs(a-b)}%"></em>'
                    f'<i style="left:{a}%"></i><i class="stress" style="left:{b}%"></i></div></div>')
    ticks = ''.join(f'<span style="left:{i*10}%">{i-2}</span>' for i in range(0,11,2))
    plot.append(f'<div class="row"><div></div><div class="axis">{ticks}</div></div>')
    (out / 'book.svg').write_text(draw_book(config))
    index = (out / 'index.html').read_text()
    fill = float(data['baseline', 'passive']['mean_fill_rate'])
    for name, value in [('PLOT', ''.join(plot)), ('ROWS', ''.join(rows)),
                        ('RUN_COUNT', str(runs)), ('FILL', f'{fill:.1%}')]:
        index = index.replace(f'<!-- {name} -->', value)
    (out / 'index.html').write_text(index)
    shutil.copytree(reference, out / 'lab', dirs_exist_ok=True)
    lab = (reference / 'report.html').read_text().replace(
        '<nav aria-label="Project documentation">',
        '<nav aria-label="Project documentation"><a href="../">Website</a> · '
        '<a href="../docs/">Handbook</a> · ', 1)
    (out / 'lab/index.html').write_text(lab)
    # Preserve existing public report and raw-data URLs bookmarked before the redesign.
    for source in reference.iterdir():
        if source.is_file(): shutil.copyfile(source, out / source.name)
        elif source.is_dir(): shutil.copytree(source, out / source.name, dirs_exist_ok=True)
    build_docs(out / 'docs')
    (out / '.nojekyll').touch()
    print(f'Mercury website ready at {out}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--out', type=Path, required=True)
    build(parser.parse_args().out)
