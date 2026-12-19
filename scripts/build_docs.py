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
           ('The engine', [('library', 'C++ library', 'examples/consumer/README.md'), ('architecture', 'Architecture', 'docs/ARCHITECTURE.md'), ('gateway', 'TCP & recovery', 'docs/GATEWAY.md'), ('performance', 'Performance', 'docs/PERFORMANCE.md')]),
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


def architecture_diagram():
    import textwrap
    if NODE:
        nodes = [('input','Command form',20,105), ('parser','Parser + Zod',220,105),
                 ('engine','Fleet state machine',420,105), ('planner','A* planner',220,240),
                 ('store','Zustand store',620,105), ('view','2D / 3D views',820,30),
                 ('storage','Browser snapshot',820,160), ('record','Recorded frames',620,285),
                 ('replay','Replay',820,285)]
        edges = [('input','parser'),('parser','engine'),('planner','engine'),('engine','store'),
                 ('store','view'),('store','storage'),('engine','record'),('record','replay')]
    else:
        nodes = [('search','Parameter search',20,35),('params','Parameters + seed',220,35),
                 ('generator','Market generator',420,35),('tape','Event tape',620,35),
                 ('policy','Execution policy',420,175),('book','Replay + order book',620,175),
                 ('fills','Individual fills',620,315),('stats','Statistics',420,315),
                 ('export','CSV + report',220,315)]
        edges = [('search','params'),('params','generator'),('generator','tape'),('tape','book'),
                 ('policy','book'),('book','fills'),('fills','stats'),('stats','export')]
    positions = {key:(x,y) for key,_,x,y in nodes}
    svg = ['<figure class="source-diagram"><svg viewBox="0 0 1020 410" role="img" aria-label="Software architecture data flow"><defs><marker id="flow-tip" markerWidth="8" markerHeight="8" refX="7" refY="4" orient="auto"><path d="M0 0L8 4L0 8" fill="none" stroke="#7e8797"/></marker></defs>']
    for source,target in edges:
        x1,y1=positions[source];x2,y2=positions[target]
        if x2 > x1: x1+=170; y1+=28; y2+=28
        elif x2 < x1: y1+=28; x2+=170; y2+=28
        else: x1+=85; x2+=85; y1+=56
        svg.append(f'<path d="M{x1} {y1}L{x2} {y2}" fill="none" stroke="#7e8797" marker-end="url(#flow-tip)"/>')
    for _,label,x,y in nodes:
        svg.append(f'<rect x="{x}" y="{y}" width="170" height="56" rx="5" fill="#f5f6f8" stroke="#b7bfcb"/>')
        for i,line in enumerate(textwrap.wrap(label,22)):
            svg.append(f'<text x="{x+85}" y="{y+33+i*16}" text-anchor="middle" font-family="sans-serif" font-size="14" fill="#28303e">{html.escape(line)}</text>')
    return ''.join(svg)+'</svg></figure>'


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
        if slug == 'architecture':
            body = re.sub(r'<pre><code class="language-mermaid">.*?</code></pre>', architecture_diagram(), body, count=1, flags=re.S)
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
        page = f'''<!doctype html><html lang="en" data-theme="light" data-project="{'node' if NODE else 'mercury'}"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="description" content="{NAME} documentation: setup, architecture and source reference."><title>{title} · {NAME} documentation</title><link rel="stylesheet" href="docs.css"><script src="docs.js" defer></script></head><body>
<a class="skip-link" href="#article">Skip to content</a><header class="docs-header"><a class="docs-brand" href="../">{NAME}</a><span class="handbook-label">Documentation</span><nav><a href="../lab/">Results</a><a href="{SOURCE}">GitHub</a><button id="theme-toggle" aria-label="Toggle color theme">◐</button><button id="menu-toggle" aria-expanded="false" aria-controls="sidebar">Contents</button></nav></header>
<aside id="sidebar"><label class="search-box"><span>Search the handbook</span><input id="docs-search" type="search" aria-label="Search documentation" placeholder="Find a concept or command…" autocomplete="off"></label><div id="search-results" hidden role="region" aria-label="Search results" aria-live="polite"></div><nav aria-label="Documentation">{sidebar}</nav><a class="sidebar-source" href="{SOURCE}/tree/main">Browse the source</a></aside>
<div class="docs-layout"><main id="article" tabindex="-1"><article>{body}</article><div class="doc-bottom"><a href="{SOURCE}/blob/main/{source}">View this page on GitHub</a><span>MIT licensed source</span></div><nav class="page-turn" aria-label="Chapter navigation">{previous}{following}</nav></main></div><div id="copy-status" role="status" aria-live="polite"></div><script type="application/json" id="search-index">{search_json}</script></body></html>'''
        (output / (slug + '.html')).write_text(page)
    print(f'{NAME}: built {len(PAGES)} handbook pages in {output}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--out', type=Path, required=True)
    build(parser.parse_args().out)
