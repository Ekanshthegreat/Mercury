#!/usr/bin/env python3
"""Package the project site, existing reports, and source-derived handbook."""
import argparse
import shutil
from pathlib import Path
from build_docs import build as build_docs

ROOT = Path(__file__).resolve().parents[1]


def build(out):
    out.mkdir(parents=True, exist_ok=True)
    for name in ['index.html', 'site.css', 'mark.svg', 'landscape.svg']:
        shutil.copyfile(ROOT / 'website' / name, out / name)
    reference = ROOT / 'examples/reference'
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
