"""Modern Workstation V2: assert exterior triangles, not only helper vertices."""
import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
ENGINE=Path(os.environ.get('MIDREATION_ENGINE',ROOT/'build/midi_generator'))
MARK='# MIDREATION_MODERN_REAR_PROFILE_V2; rear I/O temporarily omitted'


def generate(folder,style='modern-workstation',keys=25,depth=150,panels='matching'):
    folder.mkdir(parents=True,exist_ok=True)
    spec=folder/'spec.board'
    spec.write_text(f'CONTROLLERTYPE controller=keyboard-synth\nKEYBED keys={keys} type=semi-weighted\n'
                    'KNOBS count=3 zone=top-left\nFADERS count=2 zone=center\nWHEELS pitch=1 mod=1\n'
                    f'STYLE chassis_style={style} synth_panel=flat control_deck_depth={depth} panels={panels}\n')
    p=subprocess.run([str(ENGINE),str(spec),str(folder),'7','1'],capture_output=True,text=True,timeout=90)
    if p.returncode:raise AssertionError(f'exit {p.returncode}: {p.stderr}')
    return json.loads((folder/'design_1.json').read_text()),(folder/'design_1.obj').read_text()


def vertices(obj):
    return [tuple(map(float,l.split()[1:4])) for l in obj.splitlines() if l.startswith('v ')]


def rear_at(tris,x,y):
    """Cast a rear-to-front ray, return the first triangle hit (minimum Z)."""
    hits=[]
    for a,b,c in tris:
        u=(b[0]-a[0],b[1]-a[1]); v=(c[0]-a[0],c[1]-a[1])
        det=u[0]*v[1]-u[1]*v[0]
        if abs(det)<1e-8:continue
        dx=x-a[0];dy=y-a[1]
        t=(dx*v[1]-dy*v[0])/det;s=(u[0]*dy-u[1]*dx)/det
        if t>=-1e-7 and s>=-1e-7 and t+s<=1+1e-7:
            hits.append(a[2]+t*(b[2]-a[2])+s*(c[2]-a[2]))
    if not hits:raise AssertionError(f'No exterior triangle at x={x}, y={y}')
    return min(hits)


class ModernRearExterior(unittest.TestCase):
    def test_full_width_nose_is_actual_outermost_surface(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            for keys,depth,panels in [(25,50,'matching'),(61,150,'walnut'),(88,250,'matching')]:
                with self.subTest(keys=keys,depth=depth,panels=panels):
                    m,o=generate(root/str(keys),keys=keys,depth=depth,panels=panels)
                    self.assertIn(MARK,o)
                    b=next(p for p in m['parts'] if p['type']=='body');p=vertices(o)
                    self.assertLess(min(v[2] for v in p),b['z']-38.)
                    self.assertGreater(min(v[2] for v in p),b['z']-41.)
                    tris=list(zip(p[0::3],p[1::3],p[2::3]))
                    # Probe the actual exterior at the two cheeks and three
                    # central locations, not just vertices inside the model.
                    for x in [b['x']+2,b['x']+b['w']*.25,b['x']+b['w']*.5,b['x']+b['w']*.75,b['x']+b['w']-2]:
                        nose=rear_at(tris,x,38.5)
                        low=rear_at(tris,x,22.)
                        high=rear_at(tris,x,55.)
                        self.assertLess(nose,b['z']-37.)
                        self.assertGreater(low-nose,20.)
                        self.assertGreater(high-nose,10.)
                        self.assertGreater(rear_at(tris,x,10.),b['z']-1.)
    def test_layout_and_other_styles(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t);m,o=generate(root/'modern')
            for style in ['classic','stage-piano','vintage-synth','elevated-controller']:
                c,raw=generate(root/style,style)
                self.assertEqual(c['parts'],m['parts'])
                self.assertEqual((c['width'],c['depth']),(m['width'],m['depth']))
                self.assertNotIn(MARK,raw)
                self.assertNotEqual(o,raw)

if __name__=='__main__':unittest.main()
