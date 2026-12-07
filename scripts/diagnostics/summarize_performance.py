"""Summarize an explicitly reviewed gameplay interval; never infer its phase."""
import argparse
import csv
import json
from pathlib import Path
import statistics


def summarize(root, start, end):
    summary = json.loads((root / 'summary.json').read_text())
    if summary.get('debugger_attached'):
        raise ValueError('Debugger runs are excluded from performance comparisons')
    rows = list(csv.DictReader((root / 'user/samples.csv').open()))
    selected = [r for r in rows if start <= float(r['running_seconds']) <= end]
    if not selected:
        raise ValueError('No samples in selected running-time interval')
    seconds = sum(float(r['interval_seconds']) for r in selected)
    frames = sum(int(r['delta_frames']) for r in selected)
    fps = [float(r['fps']) for r in selected]
    return dict(run=str(root.resolve()), interval_running_seconds=[start,end],
        phase='USER_REVIEW_REQUIRED', samples=len(selected), sampled_seconds=round(seconds,3),
        frames=frames, mean_fps=round(frames/seconds,3), median_sample_fps=statistics.median(fps),
        min_sample_fps=min(fps), max_sample_fps=max(fps),
        time_at_least_29_fps_percent=round(100*sum(float(r['interval_seconds']) for r in selected if float(r['fps'])>=29)/seconds,2),
        clean_exit=summary.get('process',{}).get('exit_code')==0,
        scope=summary.get('scope'), executable_sha256=summary.get('executable_sha256'))

if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--run',type=Path,action='append',required=True)
    p.add_argument('--start',type=float,required=True)
    p.add_argument('--end',type=float,required=True)
    p.add_argument('--output',type=Path)
    a=p.parse_args()
    if a.start<0 or a.end<=a.start: p.error('Require 0 <= start < end')
    result=[summarize(r,a.start,a.end) for r in a.run]
    text=json.dumps(result,indent=2)
    if a.output: a.output.write_text(text)
    print(text)
