"""Report regression checks; requires tools/requirements-report.txt."""
import csv
import importlib.util
import json
import tempfile
from pathlib import Path
from PIL import Image

spec=importlib.util.spec_from_file_location('make_report',Path(__file__).with_name('make_report.py'))
report=importlib.util.module_from_spec(spec); spec.loader.exec_module(report)
with tempfile.TemporaryDirectory(dir=Path(__file__).resolve().parents[2]/'build') as folder:
    root=Path(folder); path=root/'field.csv'
    summary={'resolution':[3,2],'methods':[{'method':'paper_robust'},{'method':'ray_retry'}],
             'excluded':1,'surface_exclusion_distance':.01}
    rows=[{'excluded':int(i==1),'w_reference_fp64':float(i%2),'paper_robust_w':float('nan') if i==0 else float(i%2),
           'ray_retry_w':float(i%2),'paper_robust_abs_error':float('nan') if i==0 else 0.,'ray_retry_abs_error':0.} for i in range(6)]
    with path.open('w',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=rows[0]); writer.writeheader(); writer.writerows(rows)
    Path(str(path)+'.summary.json').write_text(json.dumps(summary))
    assert report.heatmap(path,root/'field.png','Regression: invalid versus excluded')
    pixels=Image.open(root/'field.png').convert('RGB').get_flattened_data()
    assert sum(r>240 and g<15 and b>240 for r,g,b in pixels)>100,'Eligible invalid values were concealed.'
    assert sum(abs(r-189)<3 and abs(g-189)<3 and abs(b-189)<3 for r,g,b in pixels)>100,'Excluded samples lost their separate color.'
    # A fully excluded query set still needs a figure, and must not crash scale selection.
    for row in rows: row['excluded']=1
    summary['excluded']=6
    with path.open('w',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=rows[0]); writer.writeheader(); writer.writerows(rows)
    Path(str(path)+'.summary.json').write_text(json.dumps(summary))
    assert report.heatmap(path,root/'empty.png','All samples excluded')
print('Report invalid/excluded colors, finite scale selection and empty-selection figures passed.')
