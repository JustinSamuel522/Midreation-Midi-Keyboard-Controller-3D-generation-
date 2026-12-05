"""Modern rear inputs: actual visible lower-shell cavity, not hidden ports."""
import json, os, subprocess, tempfile, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
ENGINE=Path(os.environ.get('MIDREATION_ENGINE',ROOT/'build/midi_generator'))
MARK='# MIDREATION_MODERN_REAR_INPUTS_V1; lower-right recessed bank'


def generate(folder,style='modern-workstation',keys=61,io='standard',panels='matching'):
    folder.mkdir(parents=True,exist_ok=True)
    spec=folder/'spec.board'
    spec.write_text(f'CONTROLLERTYPE controller=keyboard-synth\nKEYBED keys={keys} type=semi-weighted\n'
                    'KNOBS count=3 zone=top-left\nWHEELS pitch=1 mod=1\n'
                    f'STYLE chassis_style={style} synth_panel=flat control_deck_depth=150 rear_io={io} panels={panels}\n')
    p=subprocess.run([str(ENGINE),str(spec),str(folder),'7','1'],capture_output=True,text=True,timeout=90)
    if p.returncode:raise AssertionError(f'generator exit {p.returncode}: {p.stderr}')
    m=json.loads((folder/'design_1.json').read_text());o=(folder/'design_1.obj').read_text()
    v=[tuple(map(float,l.split()[1:4])) for l in o.splitlines() if l.startswith('v ')]
    return m,o,list(zip(v[0::3],v[1::3],v[2::3]))


def first_hit(tris,x,y):
    hits=[]
    for a,b,c in tris:
        u=(b[0]-a[0],b[1]-a[1]);v=(c[0]-a[0],c[1]-a[1]);det=u[0]*v[1]-u[1]*v[0]
        if abs(det)<1e-9:continue
        dx=x-a[0];dy=y-a[1]
        t=(dx*v[1]-dy*v[0])/det;s=(u[0]*dy-u[1]*dx)/det
        if t>=-1e-7 and s>=-1e-7 and t+s<=1+1e-7:hits.append(a[2]+t*(b[2]-a[2])+s*(c[2]-a[2]))
    if not hits:raise AssertionError(f'No mesh at {x},{y}')
    return min(hits)


class ModernRearInputs(unittest.TestCase):
    def test_visible_recess_and_socket_opening(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            for keys,panels in [(25,'matching'),(61,'walnut'),(88,'matching')]:
                with self.subTest(keys=keys,panels=panels):
                    m,o,tris=generate(root/str(keys),keys=keys,panels=panels)
                    self.assertIn(MARK,o)
                    b=next(p for p in m['parts'] if p['type']=='body')
                    x,z,w=b['x'],b['z'],b['w'];left=x+25.;width=min(154.,w-50.);center=left+width*.5
                    self.assertGreater(first_hit(tris,left+1.5,9.35),z+4.5)
                    self.assertGreater(first_hit(tris,center,9.35),z+5.3) # MIDI socket aperture
                    self.assertLess(first_hit(tris,x+w-35.,9.35),z+1.) # opposite side closed
                    for px in (x+2.,x+w*.25,x+w*.5,x+w-2.):
                        self.assertLess(first_hit(tris,px,38.5),z-37.) # approved V2 nose
    def test_none_closes_recess_and_keeps_layout(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t);a,ao,at=generate(root/'on');b,bo,bt=generate(root/'off',io='none')
            self.assertIn(MARK,ao);self.assertNotIn(MARK,bo)
            self.assertEqual(a['parts'],b['parts'])
            body=next(p for p in a['parts'] if p['type']=='body')
            x=body['x']+26.5;y=9.35
            self.assertGreater(first_hit(at,x,y)-first_hit(bt,x,y),4.)
            for x in [body['x']+2.,body['x']+body['w']*.5]:
                self.assertAlmostEqual(first_hit(at,x,38.5),first_hit(bt,x,38.5),places=3)
    def test_other_chassis_do_not_get_modern_bank(self):
        with tempfile.TemporaryDirectory() as t:
            for style in ('classic','stage-piano','vintage-synth','elevated-controller'):
                with self.subTest(style=style):
                    _,o,_=generate(Path(t)/style,style=style)
                    self.assertNotIn(MARK,o)

if __name__=='__main__':unittest.main()
