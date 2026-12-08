"""Freeze completed experiment evidence and build original report/page assets.

Usage: python tools/finalize_submission.py results/checkpoint16/<run>
Requires tools/requirements-report.txt. Does not publish, commit or run GPU work.
"""
from pathlib import Path
import importlib.util
import json
import shutil
import sys
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('experiment_report',ROOT/'tools/checkpoint16/make_report.py')
mr=importlib.util.module_from_spec(spec); spec.loader.exec_module(mr)
LABEL={'brute_force':'Brute force','paper_base':'Uncorrected','paper_robust':'Paper robust','ray_retry':'Ray retry'}
BASES=['01-typical','02-edge-vertex','03-high-boundary']

def tex(text):
    return str(text).replace('\\',r'\textbackslash{}').replace('_',r'\_').replace('%',r'\%').replace('&',r'\&')

def main():
    if len(sys.argv)!=2: raise SystemExit(__doc__)
    run=Path(sys.argv[1]).resolve()
    if not (run/'results.md').exists(): raise SystemExit('Experiment runner has not finished its report yet.')
    if (run/'failures.txt').exists() and (run/'failures.txt').read_text(encoding='utf-8-sig').strip():
        raise SystemExit('Resolve incomplete runs in failures.txt before freezing a final submission.')
    assets=ROOT/'docs/assets'; evidence=ROOT/'docs/results'; report=ROOT/'docs/report'
    for p in [assets,evidence,report,evidence/'benchmarks',evidence/'accuracy']: p.mkdir(parents=True,exist_ok=True)
    observations=[]
    for folder in ['accuracy','ablation']: observations+=mr.accuracy_records(run/folder)
    if any(x['error'] for x in observations): raise SystemExit('An accuracy run did not produce a summary.')
    accuracy={}
    for r in observations: accuracy.setdefault((r['case'],r['source'],r['method']),r)
    accuracy=list(accuracy.values())
    benchmarks=[]
    for p in sorted((run/'benchmark').glob('*.json')):
        d=mr.read_json(p); benchmarks.append(d); shutil.copy2(p,evidence/'benchmarks'/p.name)
    for folder in ['accuracy','ablation']:
        for p in (run/folder).glob('*.summary.json'): shutil.copy2(p,evidence/'accuracy'/p.name)
    def measured(case,method,resolution=(1920,1080)):
        for b in benchmarks:
            if b['case_id']==case and tuple(b['resolution'])==resolution:
                for m in b['methods']:
                    if m['method']==method: return m
        raise RuntimeError(f'Missing measured {case}/{method}/{resolution}; do not substitute an estimate.')
    native={(c,m):measured(c,m) for c in BASES[:2] for m in ['paper_robust','ray_retry']}
    summary={'run':run.name,'run_metadata':mr.read_json(run/'run.json'),'accuracy':accuracy,'benchmarks':benchmarks,
             'skipped_steps':[r for r in mr.read_jsonl(run/'benchmark/ladder.jsonl') if r['status'].startswith('skipped')],
             'accuracy_passed':sum(r['passed'] for r in accuracy),'accuracy_rows':len(accuracy)}
    (evidence/'summary.json').write_text(json.dumps(summary,indent=2)+'\n',encoding='utf8')
    for filename in ['run.json','resumes.jsonl','source-sha256.json']:
        if (run/filename).exists(): shutil.copy2(run/filename,evidence/filename)
    for p in (run/'tables').glob('*.csv'): shutil.copy2(p,evidence/p.name)
    for p in (run/'figures').glob('*.png'): shutil.copy2(p,assets/p.name)

    # Original pipeline figure: a schematic of this implementation, not a paper screenshot.
    fig,ax=plt.subplots(figsize=(12,2.9),constrained_layout=True); ax.set(xlim=(0,12),ylim=(0,3)); ax.axis('off')
    boxes=[(.1,1.6,'OBJ + indexed topology\nCPU preprocessing'),(2.5,1.6,'Vertex / boundary / CSR\nBLAS + TLAS cached'),
           (4.9,1.6,'Vulkan all-hit rays\n+ boundary cones'),(7.3,1.6,'Local patch OR retries\nGPU flagged fallback'),(9.7,1.6,'Winding fields + 3D\nlinked slice viewer')]
    for x,y,label in boxes:
        ax.add_patch(FancyBboxPatch((x,y),2.15,.95,boxstyle='round,pad=.07',facecolor='#e3f2fa',edgecolor='#257de0'))
        ax.text(x+1.075,y+.475,label,ha='center',va='center',fontsize=9)
        if x<9: ax.annotate('',(x+2.36,y+.475),(x+2.2,y+.475),arrowprops={'arrowstyle':'->','color':'#257de0'})
    ax.text(6,.65,'Offline accuracy: FP64 distance mask + FP64 surface reference + saved CPU checks\nTiming: warmed caches; alternating AB/BA; separate GPU / CPU / wall / allocation metrics',ha='center',va='center',fontsize=10)
    fig.savefig(assets/'pipeline.png',dpi=180); fig.savefig(assets/'pipeline.svg'); plt.close(fig)

    # Six actual fields: the two planned methods for each primary family.
    fig,axes=plt.subplots(3,2,figsize=(10.5,7),constrained_layout=True)
    cmap=plt.get_cmap('viridis').copy(); cmap.set_bad('#ff00ff')
    for row,case in enumerate(BASES):
        entries=[e for e in mr.read_jsonl(run/'accuracy/index.jsonl') if e['case']==case and e['source']=='slice64x36' and e['manifest_pair']]
        if not entries: raise RuntimeError(f'Missing primary heatmap CSV {case}')
        path=run/'accuracy'/entries[0]['csv']; data=np.genfromtxt(path,delimiter=',',names=True)
        details=mr.read_json(Path(str(path)+'.summary.json')); width,height=details['resolution']
        excluded=data['excluded'].astype(bool).reshape(height,width)
        for col,m in enumerate(details['methods']):
            ax=axes[row,col]; value=data[m['method']+'_w'].reshape(height,width)
            im=ax.imshow(value,origin='lower',cmap=cmap,vmin=0,vmax=1,interpolation='nearest')
            overlay=np.zeros((height,width,4)); overlay[excluded]=[.74,.74,.74,1]; ax.imshow(overlay,origin='lower',interpolation='nearest')
            ax.set_title(case+' | '+LABEL[m['method']],fontsize=11); ax.set_xticks([]); ax.set_yticks([]); ax.grid(False)
        shutil.copy2(path,evidence/path.name)
    fig.colorbar(im,ax=axes,shrink=.65,label='winding number (fixed scale)')
    fig.savefig(assets/'three-comparisons.png',dpi=180); plt.close(fig)

    # Before/after figure only from the saved audit JSON; never from remembered numbers.
    audit=[(BASES[0],ROOT/'results/audit-20261208/typical-1080p.json'),(BASES[1],ROOT/'results/audit-20261208/aligned-1080p.json')]
    if all(p.exists() for _,p in audit):
        before=[]; after=[]; labels=[]
        for case,p in audit:
            d=mr.read_json(p); shutil.copy2(p,evidence/('before-'+p.name))
            for m in d['methods']:
                labels.append(case[:2]+' '+LABEL[m['method']]); before.append(m['gpu_compute_ms']['mean'])
                after.append(native[(case,m['method'])]['gpu_compute_ms']['mean'])
        x=np.arange(len(labels)); fig,ax=plt.subplots(figsize=(9,3.7),constrained_layout=True)
        ax.bar(x-.18,before,.36,color='#8d99ae',label='Before (3 measured runs)'); ax.bar(x+.18,after,.36,color='#00a896',label='Optimized (see run count)')
        ax.axhline(16.6,color='#cb4444',linestyle='--',label='16.6 ms target'); ax.set_yscale('log'); ax.set_ylabel('GPU compute ms, 1920 x 1080')
        ax.set_xticks(x,labels,rotation=12); ax.legend(fontsize=8); fig.savefig(assets/'optimization.png',dpi=180); plt.close(fig)
    else:
        print('Skipping optimization.png: results/audit-20261208 before-optimization JSON is not on this machine.')

    def gpu(c,m): return native[(c,m)]['gpu_compute_ms']['mean']
    def wall(c,m): return native[(c,m)]['run_wall_ms']['mean']
    memory=max(m['isolated_memory']['device_local_peak_overhead_excluding_input_mesh_bytes']/1e6 for m in native.values())
    macros={'TypicalRobust':f'{gpu(BASES[0],"paper_robust"):.2f}','TypicalRetry':f'{gpu(BASES[0],"ray_retry"):.2f}',
            'AlignedRobust':f'{gpu(BASES[1],"paper_robust"):.2f}','AlignedRetry':f'{gpu(BASES[1],"ray_retry"):.2f}',
            'TypicalRobustWall':f'{wall(BASES[0],"paper_robust"):.1f}','TypicalRetryWall':f'{wall(BASES[0],"ray_retry"):.1f}',
            'NativeMemory':f'{memory:.2f}','AccuracyPassed':summary['accuracy_passed'],'AccuracyRows':len(accuracy),
            'AccuracyFailed':len(accuracy)-summary['accuracy_passed'],'RunIdentifier':run.name}
    (report/'data.tex').write_text('\n'.join('\\newcommand{\\'+k+'}{'+str(v)+'}' for k,v in macros.items())+'\n')
    lines=[r'\begin{table*}[t]\centering\small',r'\caption{Primary $64\times36$ slice accuracy, after the predefined distance exclusion.}\label{tab:accuracy}',
           r'\begin{tabular}{llrrrr}\toprule Case & Method & Eligible & MAE & Max error & Agreement \\\midrule']
    for case in BASES:
        for method in ['brute_force','paper_robust','ray_retry']:
            r=next(r for r in accuracy if r['case']==case and r['source']=='slice64x36' and r['method']==method)
            lines.append(f"{tex(case)} & {LABEL[method]} & {r['eligible']}/{r['queries']} & {r['mae']:.2e} & {r['max']:.2e} & {100*r['agreement']:.4f}\\% \\\\")
    lines += [r'\bottomrule\end{tabular}\end{table*}',r'\begin{table*}[t]\centering\small',
              r'\caption{Measured GPU compute and whole-run wall times at $1920\times1080$; every pixel is evaluated, with no surface exclusion. Memory is isolated tracked device-local overhead excluding the original mesh. Raw invalid counts include on-surface queries.}\label{tab:performance}',
              r'\begin{tabular}{llrrrrr}\toprule Case & Method & GPU ms & Wall ms & Overhead MB & Runs & Raw invalid \\\midrule']
    for case in BASES:
        for method in ['brute_force','paper_base','paper_robust','ray_retry']:
            m=measured(case,method)
            lines.append(f"{case[:2]} & {LABEL[method]} & {m['gpu_compute_ms']['mean']:.2f} & {m['run_wall_ms']['mean']:.1f} & {m['isolated_memory']['device_local_peak_overhead_excluding_input_mesh_bytes']/1e6:.2f} & {len(m['samples'])} & {m['samples'][0]['work']['invalid']} \\\\")
    lines += [r'\bottomrule\end{tabular}\end{table*}']
    (report/'tables.tex').write_text('\n'.join(lines)+'\n')
    shutil.copy2(run/'results.md',evidence/'full-results.md')
    print('Frozen evidence, figures, and ACM data/tables:',evidence)

if __name__=='__main__': main()
