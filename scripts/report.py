#!/usr/bin/env python3
"""Render Mercury's exported results; Python standard library only."""
import argparse
import csv
import html
import json
import math
import re
from pathlib import Path
from report_replay import execution_replay


def chart(rows, field, title):
    width, height = 760, 300
    values = [float(row[field]) for row in rows]
    lo, hi = min(0, min(values)), max(0, max(values))
    if hi == lo:
        hi = lo + 1
    padding = (hi - lo) * 0.12
    lo -= padding
    hi += padding
    def x(value):
        return 140 + (value - lo) / (hi - lo) * 570
    parts = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}" role="img" aria-label="{html.escape(title)}">',
             '<rect width="760" height="300" fill="white"/>',
             f'<text x="18" y="27" font-size="18" font-family="Times New Roman">{html.escape(title)}</text>']
    for index in range(6):
        value = lo + index * (hi - lo) / 5
        px = x(value)
        parts += [f'<path d="M{px:.2f},45V250" stroke="#e4e4dc"/>',
                  f'<text x="{px:.2f}" y="275" text-anchor="middle" font-size="12" font-family="Times New Roman">{value:.1f}</text>']
    parts.append(f'<path d="M{x(0):.2f},45V250" stroke="#8b8c80"/>')
    for i, row in enumerate(rows):
        py, value = 60 + i * 38, float(row[field])
        parts += [f'<text x="128" y="{py+17}" text-anchor="end" font-size="13" font-family="Times New Roman">{html.escape(row["policy"])}</text>',
                  f'<rect x="{min(x(0),x(value)):.2f}" y="{py}" width="{abs(x(value)-x(0)):.2f}" height="24" fill="#8295ae"/>']
        if field == 'mean_ticks':
            se = float(row['standard_error_ticks'])
            parts.append(f'<path d="M{x(value-se):.2f},{py+12}H{x(value+se):.2f}" stroke="#192330" stroke-width="2"/>')
    parts += ['<text x="425" y="295" text-anchor="middle" font-size="12" font-family="Times New Roman">Cost: ticks per parent-order share; lower is better</text>', '</svg>']
    return '\n'.join(parts)


def read_intervals(directory, name, lower, upper, summary):
    path = directory / name
    if not path.exists():
        return {}
    expected = {(row['regime'], row['policy']): int(row['runs']) for row in summary}
    paired = name == 'paired_uncertainty.csv'
    required = {'regime', 'policy', 'runs', 'resamples', 'bootstrap_seed', lower, upper}
    if paired:
        required.add('baseline')
    intervals = {}
    with path.open(newline='') as stream:
        reader = csv.DictReader(stream)
        fields = reader.fieldnames or []
        if not required.issubset(fields) or len(fields) != len(set(fields)):
            raise ValueError('Invalid uncertainty header in ' + name)
        for row in reader:
            try:
                key = (row['regime'], row['policy'])
                lo, hi = float(row[lower]), float(row[upper])
                runs, resamples = int(row['runs']), int(row['resamples'])
                seed = int(row['bootstrap_seed'])
            except (KeyError, TypeError, ValueError) as error:
                raise ValueError('Invalid uncertainty row in ' + name) from error
            if (key in intervals or key not in expected or runs != expected[key] or runs < 2
                    or runs > 10000 or not 40 <= resamples <= 5000 or runs * resamples > 2000000
                    or not 0 <= seed < 2**64 or None in row or None in row.values()
                    or not math.isfinite(lo) or not math.isfinite(hi) or lo > hi
                    or (paired and row['baseline'] != 'twap')
                    or (paired and row['policy'] == 'twap' and (lo != 0 or hi != 0))):
                raise ValueError('Invalid uncertainty row in ' + name)
            intervals[key] = (lo, hi, resamples)
    if set(intervals) != {key for key, runs in expected.items() if runs >= 2}:
        raise ValueError('Incomplete uncertainty export in ' + name)
    return intervals


def render(directory):
    manifest = json.loads((directory / 'manifest.json').read_text())
    latency = manifest['execution'].get('submission_latency_ns', 0)
    if not isinstance(latency, int) or isinstance(latency, bool) or not 0 <= latency <= 3600_000_000_000:
        raise ValueError('Invalid submission latency in manifest')
    with (directory / 'summary.csv').open(newline='') as f:
        rows = list(csv.DictReader(f))
    if not rows:
        raise ValueError('Empty summary')
    numeric = ['mean_ticks', 'standard_error_ticks', 'p95_ticks', 'cvar95_ticks',
               'mean_fill_rate', 'paired_mean_vs_twap', 'paired_se_vs_twap']
    for row in rows:
        if any(not math.isfinite(float(row[key])) for key in numeric):
            raise ValueError('Non-finite summary')
        if not 0 <= float(row['mean_fill_rate']) <= 1:
            raise ValueError('Fill rate outside [0, 1]')
        if any(float(row[k]) < 0 for k in ('standard_error_ticks', 'paired_se_vs_twap')):
            raise ValueError('Negative standard error')
    keys = [(row['regime'], row['policy']) for row in rows]
    if len(keys) != len(set(keys)):
        raise ValueError('Duplicate summary policy/regime')
    if any(int(row['runs']) != manifest['runs'] or int(row['runs']) < 1 for row in rows):
        raise ValueError('Summary run count does not match manifest')
    regimes = list(dict.fromkeys(row['regime'] for row in rows))
    if any(not re.fullmatch(r'[a-zA-Z0-9_-]+', name) for name in regimes):
        raise ValueError('Invalid regime name')
    # Pairing on identical seeds means the average difference must equal
    # the difference of means, up to rounding in the separate reductions.
    twap = {r['regime']: float(r['mean_ticks']) for r in rows if r['policy'] == 'twap'}
    for row in rows:
        baseline = twap.get(row['regime'])
        if baseline is None:
            raise ValueError('Missing TWAP baseline')
        delta = float(row['mean_ticks']) - baseline
        if not math.isclose(float(row['paired_mean_vs_twap']), delta, abs_tol=1e-9):
            raise ValueError('Inconsistent paired mean versus TWAP')
        if row['policy'] == 'twap' and float(row['paired_se_vs_twap']) != 0:
            raise ValueError('Nonzero TWAP self-comparison error')
    tails = read_intervals(directory, 'tail_uncertainty.csv', 'cvar95_lower_ticks', 'cvar95_upper_ticks', rows)
    paired = read_intervals(directory, 'paired_uncertainty.csv', 'mean_difference_lower_ticks', 'mean_difference_upper_ticks', rows)
    options, panels = [], []
    for index, regime in enumerate(regimes):
        group = [r for r in rows if r['regime'] == regime]
        mean_svg = chart(group, 'mean_ticks', 'Single-run replay cost' if manifest['mode']=='replay' else 'Mean cost with ±1 standard error')
        tail_svg = chart(group, 'cvar95_ticks', 'Single-run cost (not a tail estimate)' if manifest['mode']=='replay' else 'Worst 5% average cost (CVaR95)')
        (directory / f'mean-{regime}.svg').write_text(mean_svg)
        (directory / f'tail-{regime}.svg').write_text(tail_svg)
        cells = ''
        for r in group:
            cells += '<tr><th scope="row">' + html.escape(r['policy']) + '</th>'
            for key in numeric:
                value = float(r[key]) * (100 if key == 'mean_fill_rate' else 1)
                cells += f'<td>{value:.3f}{"%" if key == "mean_fill_rate" else ""}</td>'
            cells += '</tr>'
        uncertainty_rows = ''
        for row in group:
            key = (regime, row['policy'])
            if key not in tails and key not in paired:
                continue
            def interval_text(interval):
                return f'[{interval[0]:.3f}, {interval[1]:.3f}] ({interval[2]} draws)' if interval else 'not exported'
            uncertainty_rows += (f'<tr><th scope="row">{html.escape(row["policy"])}</th>'
                                 f'<td>{interval_text(tails.get(key))}</td><td>{interval_text(paired.get(key))}</td></tr>')
        uncertainty = ''
        if uncertainty_rows:
            uncertainty = ('<details><summary>95% bootstrap intervals</summary><p class="interval-note">'
                'Percentile intervals conditional on these observed runs. Paired differences resample per-seed '
                'policy costs against TWAP; negative differences mean lower cost. Small holdouts may miss rare tails. '
                'Intervals do not account for model error or regime selection.</p><div class="table-wrap"><table>'
                '<thead><tr><th>Policy</th><th>CVaR95, ticks/share</th><th>Mean difference vs TWAP, ticks/share</th></tr></thead>'
                f'<tbody>{uncertainty_rows}</tbody></table></div></details>')
        label = html.escape(regime.replace('_', ' ').title())
        options.append(f'<option value="{index}">{label}</option>')
        panels.append(f'''<section class="regime" data-index="{index}" {"hidden" if index else ""}>
<h2>{label}</h2><div class="charts"><figure>{mean_svg}</figure><figure>{tail_svg}</figure></div>
<details open><summary>Exact results</summary><div class="table-wrap"><table><thead><tr><th>Policy</th><th>Mean</th><th>SE</th><th>P95</th><th>CVaR95</th><th>Fill rate</th><th>Δ vs TWAP</th><th>Paired SE</th></tr></thead><tbody>{cells}</tbody></table></div>{uncertainty}</details></section>''')
    page = '''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Mercury · Execution stress report</title><style>
body{max-width:44em;margin:2em auto;padding:0 1em;color:black;background:white;font:17px/1.35 "Times New Roman",Times,serif}
header{text-align:center;border-bottom:1px solid #888;padding-bottom:1em}
h1{line-height:1;margin:0 0 .5em}h1 span{font-size:.67em;font-weight:normal}
h2{font-size:1.25em;margin:1em 0 .4em}
p{margin:.6em 0}
.controls{margin:1.2em 0}
select,button{font:inherit;cursor:pointer}
select{margin-left:.6em}
.tag,.trace-note,.controls p{font-size:.92em}
.replay-heading,.tape-controls,#policy-buttons{display:flex;align-items:center;flex-wrap:wrap;gap:.6em}
.replay-heading{justify-content:space-between;align-items:baseline}
.replay-heading h2{margin-top:.3em}
#policy-buttons button{background:none;color:#0000bc;border:0;padding:0;text-decoration:underline}
#policy-buttons button[aria-pressed=true]{color:black;font-weight:bold;text-decoration:none}
svg{display:block;width:100%;height:auto}
.axis-label{font:18px "Times New Roman";fill:#222}
.tape-controls input{flex:1;min-width:70px;accent-color:#173d75}
figure{margin:1em 0}
section{border-bottom:1px solid #888;padding:1em 0}
summary{cursor:pointer;color:#0000bc;text-decoration:underline}
details{margin:1em 0}
.table-wrap,pre{overflow:auto}
table{border-collapse:collapse;width:100%;border-block:1px solid;font-variant-numeric:tabular-nums;font-size:.92em;margin:.7em 0}
thead{border-bottom:1px solid}
th,td{text-align:right;padding:.25em;white-space:nowrap}
th:first-child,td:first-child{text-align:left}
pre{font-size:.85em}
@media(max-width:550px){body{font-size:16px;margin:1em auto}.axis-label{font-size:24px}.tape-controls{gap:.4em}}
</style><main><header><h1>Mercury<br><span>Execution experiment results</span></h1>
<nav aria-label="Project documentation">[<a href="https://github.com/Ekanshthegreat/Mercury">Source</a>] [<a href="https://github.com/Ekanshthegreat/Mercury/blob/main/docs/EXPERIMENTS.md">Experiment design</a>] [<a href="https://github.com/Ekanshthegreat/Mercury/blob/main/docs/TAPES.md">Replay guide</a>]</nav></header>
'''
    count = manifest['runs']
    training = manifest['training_runs']
    mode = manifest['mode']
    page += f'<div class="controls"><label for="regime">Market regime</label><select id="regime">{"".join(options)}</select><p>{count} evaluation seeds per regime · {manifest["execution"]["quantity"]:,} shares · {manifest["execution"]["horizon_ns"]/1e9:g} virtual seconds · {mode} run · maker fee {manifest["execution"].get("maker_fee_ticks",0):g} · taker fee {manifest["execution"].get("taker_fee_ticks",0):g} ticks/share</p></div>'
    if mode=='replay':
        page += '<p class="notes">This is a replay of one saved market tape. The charts describe that single run, not a statistical estimate of mean or tail risk.</p>'
    page += execution_replay(directory, manifest, regimes)
    page += ''.join(panels)
    tape_links = ' · '.join(f'<a href="tapes/{html.escape(path.name, quote=True)}">{html.escape(path.stem.replace("_", " "))} tape</a>' for path in sorted((directory / 'tapes').glob('*.mtape')))
    interpretation = (
        'The table shows one realized execution outcome per policy on the same saved market stream. Standard errors are unavailable with one observation; P95 and CVaR95 collapse to that observation. Use repeated independent tapes for distributional claims.'
        if mode == 'replay' else
        f'Mean error bars show one sample standard error. Δ vs TWAP uses paired seed differences; a negative number means lower cost. Tail estimates from {count} seeds are noisy: the worst 5% spans only {count*.05:g} observations, with fractional boundary weighting.'
    )
    uncertainty_links = ' · '.join(f'<a href="{name}">{label}</a>' for name, label in [('tail_uncertainty.csv', 'CVaR95 intervals'), ('paired_uncertainty.csv', 'Paired mean intervals')] if (directory / name).is_file())
    page += f'''<details class="notes"><summary>Method, data and configuration</summary><p>{interpretation}</p>
<p>Search uses {manifest['candidates']} candidates and {training} training seeds per candidate. Evaluation starts at seed {manifest['first_evaluation_seed']}; search and evaluation seeds are disjoint for stress runs. Neighbors change only market-order intensity by ±10% within the search bounds.</p>
<p>Fixed submission delay: {latency / 1_000_000:g} ms. At most one submission is in flight; cancels are immediate. External events precede equal-time arrivals. At the deadline, pending submissions expire and the common immediate closeout runs. No feed delay, cancellation delay or network jitter is modeled.</p>
<p>External event times, prices, quantities and cancellation IDs are frozen before execution. Policy orders affect replayed queues and fills, but do not change external arrival rates. Fees are explicit per-filled-share inputs, not calibrated exchange schedules. No empirical calibration, price prediction, live trading or GPU performance is claimed.</p>
<p><a href="runs.csv">Raw runs</a> · <a href="summary.csv">Summary</a> · <a href="decisions.csv">First-seed decisions</a> · <a href="fills.csv">Individual fills</a> · <a href="market_events.csv">First-seed market events</a> · <a href="manifest.json">Configuration</a></p>
<p>Uncertainty exports: {uncertainty_links or "not included in this export"}</p>
<p>Replay files: {tape_links or "not available in this export"}</p>
<details><summary>Full configuration</summary><pre>{html.escape(json.dumps(manifest,indent=2))}</pre></details></details>
</main><script>document.querySelector('#regime').addEventListener('change',e=>{{document.querySelectorAll('.regime').forEach(p=>{{p.hidden=p.dataset.index!==e.target.value;}});}});</script></html>'''
    (directory / 'report.html').write_text(page)
    return directory / 'report.html'


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    args = parser.parse_args()
    print(render(args.directory))
