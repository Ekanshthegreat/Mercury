"""Embed the first exported seed's fills in the standalone report."""
import csv
import html
import json
import math
from pathlib import Path


def execution_replay(directory, manifest, regimes):
    source = directory / 'fills.csv'
    if not source.exists():
        return ''
    seed = manifest['first_evaluation_seed']
    traces = {regime: {} for regime in regimes}
    with source.open(newline='') as stream:
        reader = csv.DictReader(stream)
        sequenced = 'fill_sequence' in (reader.fieldnames or [])
        for expected, row in enumerate(reader, 1):
            # The counter spans the entire file, including seeds we do not display.
            if sequenced and row['fill_sequence'] != str(expected):
                raise ValueError(f'Expected fill sequence {expected}')
            if int(row['seed']) != seed or row['regime'] not in traces:
                continue
            time = int(row['time_ns']) / 1e9
            quantity = int(row['quantity'])
            if not math.isfinite(time) or time < 0 or quantity <= 0:
                raise ValueError('Invalid fill replay data')
            traces[row['regime']].setdefault(row['policy'], []).append([time, quantity])
    for policies in traces.values():
        for points in policies.values():
            points.sort(key=lambda point: point[0])
            total = 0
            for point in points:
                total += point[1]
                if total > manifest['execution']['quantity']:
                    raise ValueError('Replay fills exceed parent quantity')
                point[1] = total
    data = json.dumps(dict(traces=traces, regimes=regimes, quantity=manifest['execution']['quantity'],
                           seconds=manifest['execution']['horizon_ns'] / 1e9), allow_nan=False).replace('<', '\\u003c')
    script = Path(__file__).with_name('report_replay.js').read_text()
    return f'''<section class="execution-replay" aria-label="Recorded execution replay">
<div class="replay-heading"><div><span class="tag">RECORDED FILLS · SEED {html.escape(str(seed))}</span>
<h2>How the order filled</h2></div><output id="filled-value"></output></div>
<div id="policy-buttons" role="group" aria-label="Execution strategy"></div>
<svg id="fill-chart" viewBox="0 0 1000 300" role="img" aria-label="Cumulative filled shares over time"></svg>
<div class="tape-controls"><button id="play-tape" type="button">Play · 4×</button>
<label for="tape-time">Time</label><input id="tape-time" type="range" min="0" step="0.1" value="0">
<output id="tape-clock"></output></div>
<p class="trace-note">One synthetic market stream. Select a strategy or scrub through its recorded fills.</p>
<script type="application/json" id="fill-data">{data}</script><script>{script}</script></section>'''
