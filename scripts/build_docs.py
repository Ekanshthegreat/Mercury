#!/usr/bin/env python3
"""Build the public handbook from versioned repository guides."""
import argparse
import html
import json
import re
import shutil
from pathlib import Path
import markdown

ROOT = Path(__file__).resolve().parents[1]
NODE = (ROOT / 'src/simulation').is_dir()
NAME = 'NodeAI' if NODE else 'Mercury'
REPO = 'NodeAI-rework' if NODE else 'Mercury'
SOURCE = f'https://github.com/Ekanshthegreat/{REPO}'
GROUPS = ([('Start here', [('index', 'Overview', 'website/handbook.md'), ('quickstart', 'Quickstart', 'website/quickstart.md')]),
           ('The system', [('architecture', 'Architecture', 'docs/ARCHITECTURE.md'), ('missions', 'Mission service', 'docs/MISSIONS.md'), ('ros2', 'ROS 2 bridge', 'docs/ROS2.md')]),
           ('Work with it', [('operations', 'Services & storage', 'docs/OPERATIONS.md'), ('demo', 'Demo walkthrough', 'docs/DEMO.md')])]
          if NODE else
          [('Start here', [('index', 'Overview', 'website/handbook.md'), ('quickstart', 'Quickstart', 'website/quickstart.md')]),
           ('The engine', [('architecture', 'Architecture', 'docs/ARCHITECTURE.md'), ('gateway', 'TCP & recovery', 'docs/GATEWAY.md'), ('performance', 'Performance', 'docs/PERFORMANCE.md')]),
           ('The experiments', [('experiments', 'Experiment design', 'docs/EXPERIMENTS.md'), ('tapes', 'Event tapes', 'docs/TAPES.md'), ('latency', 'Latency study', 'docs/LATENCY.md')])])
PAGES = [page for _, pages in GROUPS for page in pages]
BY_SOURCE = {source.lower(): slug + '.html' for slug, _, source in PAGES}
BY_SOURCE['readme.md'] = 'index.html'


def rewrite_link(match):
    attr, value = match.group(1), html.unescape(match.group(2))
    if re.match(r'^(https?:|mailto:|#|data:)', value):
        return match.group(0)
    target, _, fragment = value.partition('#')
    target = target.removeprefix('./')
    candidate = target if target.startswith('website/') else 'docs/' + target
    if candidate.lower() in BY_SOURCE:
        link = BY_SOURCE[candidate.lower()] + ('#' + fragment if fragment else '')
    elif target.startswith('images/'):
        link = target
    else:
        repo_path = ('docs/' + target)
        parts = []
        for part in repo_path.split('/'):
            if part == '..':
                if parts: parts.pop()
            elif part != '.': parts.append(part)
        link = SOURCE + '/blob/main/' + '/'.join(parts) + ('#' + fragment if fragment else '')
    return f'{attr}="{html.escape(link, quote=True)}"'


def diagram():
    steps = ([('Command', 'Typed tasks from a constrained parser. Zod checks each plan before the fleet changes.'),
              ('Fleet engine', 'Pure state transitions advance simulated time. A* checks routes and robot clearance.'),
              ('Record & render', 'Zustand stores live state. React and Three.js render it. Recorded snapshots power replay.'),
              ('ROS 2 bridge', 'The separate ROS runtime sends Nav2 actions over a bridge. The local simulator does not drive hardware.')]
             if NODE else
             [('Input', 'A TCP command or an external event tape enters through a validation boundary.'),
              ('Order book', 'Sorted price levels, FIFO queues and an ID index determine each exact fill.'),
              ('Execution', 'Policies observe current state. Independent books receive the same external events.'),
              ('Evidence', 'Per-fill accounting becomes CSV exports, paired statistics and the experiment report.')])
    buttons = ''.join(f'<button data-step="{i}" aria-pressed="{str(i == 0).lower()}"><span>{html.escape(title)}</span><svg viewBox="0 0 100 50" aria-hidden="true"><path d="M5 35H28V15H50V35H72V15H95"/><circle cx="50" cy="35" r="4"/></svg></button>' for i, (title, _) in enumerate(steps))
    data = html.escape(json.dumps([description for _, description in steps]), quote=True)
    return f'<section class="architecture-map" aria-label="Interactive architecture"><div class="architecture-steps">{buttons}</div><p id="step-description" data-descriptions="{data}">{steps[0][1]}</p></section>'


def build(output):
    output.mkdir(parents=True, exist_ok=True)
    for name in ['docs.css', 'docs.js']:
        shutil.copyfile(ROOT / 'website' / name, output / name)
    if (ROOT / 'docs/images').exists():
        shutil.copytree(ROOT / 'docs/images', output / 'images', dirs_exist_ok=True)
    rendered, search = {}, []
    for slug, title, source in PAGES:
        md = markdown.Markdown(extensions=['fenced_code', 'tables', 'toc', 'sane_lists'])
        body = md.convert((ROOT / source).read_text())
        body = re.sub(r'(href|src)="([^"]+)"', rewrite_link, body)
        if slug in ['index', 'architecture']:
            body = re.sub(r'(</h1>)', r'\1' + diagram(), body, count=1)
        body = re.sub(r'<pre><code class="language-mermaid">(.*?)</code></pre>', r'<details class="diagram-source"><summary>Diagram source</summary><pre><code>\1</code></pre></details>', body, flags=re.S)
        for section in re.split(r'(?=<h[123] id=)', body):
            heading = re.search(r'<h[123] id="([^"]+)">(.*?)</h[123]>', section)
            text = html.unescape(re.sub('<[^>]+>', ' ', section))
            text = re.sub(r'\s+', ' ', text).strip()
            if text:
                search.append({'title': title + (' / ' + re.sub('<[^>]+>', '', heading[2]) if heading else ''), 'href':slug+'.html'+('#'+heading[1] if heading else ''), 'text':text[:2400]})
        rendered[slug] = (body, md.toc)
    search_json = json.dumps(search).replace('<', '\\u003c')
    for number, (slug, title, source) in enumerate(PAGES):
        sidebar = ''.join('<section><p>' + group + '</p>' + ''.join(f'<a href="{s}.html" {"aria-current=page" if s == slug else ""}>{t}</a>' for s, t, _ in pages) + '</section>' for group, pages in GROUPS)
        body, toc = rendered[slug]
        previous = f'<a href="{PAGES[number-1][0]}.html"><small>Previous</small>{PAGES[number-1][1]}</a>' if number else '<span></span>'
        following = f'<a href="{PAGES[number+1][0]}.html"><small>Next</small>{PAGES[number+1][1]}</a>' if number+1 < len(PAGES) else '<span></span>'
        page = f'''<!doctype html><html lang="en" data-project="{'node' if NODE else 'mercury'}"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="description" content="{NAME} engineering handbook: architecture, setup and reproducible examples."><title>{title} · {NAME} handbook</title><link rel="stylesheet" href="docs.css"><script src="docs.js" defer></script></head><body>
<a class="skip-link" href="#article">Skip to content</a><header class="docs-header"><a class="docs-brand" href="../">{NAME.lower()}<span>.</span></a><span class="handbook-label">ENGINEERING HANDBOOK</span><nav><a href="../">Website</a><a href="{SOURCE}">GitHub</a><button id="theme-toggle" aria-label="Toggle color theme">◐</button><button id="menu-toggle" aria-expanded="false" aria-controls="sidebar">Contents</button></nav></header>
<aside id="sidebar"><label class="search-box"><span>Search the handbook</span><input id="docs-search" type="search" placeholder="Find a concept or command…" autocomplete="off"></label><div id="search-results" hidden role="region" aria-label="Search results" aria-live="polite"></div><nav aria-label="Documentation">{sidebar}</nav><a class="sidebar-source" href="{SOURCE}/tree/main">Browse the source</a></aside>
<div class="docs-layout"><main id="article" tabindex="-1"><div class="doc-eyebrow">{NAME.upper()} / {title.upper()}</div><article>{body}</article><div class="doc-bottom"><a href="{SOURCE}/blob/main/{source}">View this page on GitHub</a><span>MIT licensed source</span></div><nav class="page-turn" aria-label="Chapter navigation">{previous}{following}</nav></main><aside class="on-this-page"><p>ON THIS PAGE</p>{toc}</aside></div><div id="copy-status" role="status" aria-live="polite"></div><script type="application/json" id="search-index">{search_json}</script></body></html>'''
        (output / (slug + '.html')).write_text(page)
    print(f'{NAME}: built {len(PAGES)} handbook pages in {output}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--out', type=Path, required=True)
    build(parser.parse_args().out)
