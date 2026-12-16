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
    for name in ['index.html', 'site.css', 'mark.svg', 'depth.js']:
        shutil.copyfile(ROOT / 'website' / name, out / name)
    reference = ROOT / 'examples/reference'
    config = json.loads((reference / 'manifest.json').read_text())['regimes']['baseline']
    with (reference / 'summary.csv').open(newline='') as source:
        baseline = {row['policy']: row for row in csv.DictReader(source) if row['regime'] == 'baseline'}
    runs, = {int(row['runs']) for row in baseline.values()}
    rows = []
    for key, label in [('aggressive', 'Immediate'), ('twap', 'TWAP'), ('pov', '15% of volume'),
                       ('adaptive', 'Adaptive'), ('passive', 'Passive')]:
        row = baseline[key]
        rows.append(f'<tr><th scope="row">{label}</th>'
                    f'<td>{float(row["mean_ticks"]):.2f}</td>'
                    f'<td>{float(row["p95_ticks"]):.2f}</td>'
                    f'<td>{float(row["mean_fill_rate"]):.1%}</td></tr>')
    illustration = draw_book(config)
    (out / 'book.svg').write_text(illustration)
    index = (out / 'index.html').read_text().replace('<!-- BOOK_GRAPHIC -->', illustration)
    index = index.replace('<!-- RUN_COUNT -->', str(runs)).replace('<!-- BASELINE_ROWS -->', ''.join(rows))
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
