"""Stage V4: continuous mounting deck and front corners, other styles intact."""
from pathlib import Path
import json, os, subprocess, tempfile, unittest, math
ROOT=Path(__file__).resolve().parents[1]
EXE=Path(os.environ.get('MIDREATION_ENGINE',ROOT/'build/midi_generator'))

BRIEF=('CONTROLLERTYPE controller=keyboard-synth\n'
       'KEYBED keys=37 type=semi-weighted\n'
       'KNOBS count=8 zone=top-left\n'
       'FADERS count=4 zone=center\n'
       'PADS count=4 zone=right\n'
       'WHEELS pitch=1 mod=1\n')

def run(root,style):
    root.mkdir(parents=True,exist_ok=True)
    spec=root/'model.board'
    spec.write_text(BRIEF+f'STYLE chassis_style={style} synth_panel=flat '
                    'brand=MIDREATION brand_position=rear-center '
                    'control_deck_depth=200 panels=matching\n')
    p=subprocess.run([str(EXE),str(spec),str(root),'7','1'],
                     text=True,capture_output=True,timeout=90)
    if p.returncode:raise AssertionError(f'{style} exited {p.returncode}: {p.stderr}')
    model=json.loads((root/'design_1.json').read_text())
    verts=[tuple(map(float,line.split()[1:4])) for line in
           (root/'design_1.obj').read_text().splitlines() if line.startswith('v ')]
    return model,verts

class StageMountingAndCorners(unittest.TestCase):
    def test_rear_radius_and_flat_deck_begin_before_controls(self):
        with tempfile.TemporaryDirectory() as t:
            data,vs=run(Path(t)/'stage','stage-piano')
            body=next(p for p in data['parts'] if p['type']=='body')
            controls=[p for p in data['parts'] if p['type'] not in
                      ('body','white_key','black_key','wheel')]
            self.assertTrue(controls)
            # No part foot extends backwards across the convex shoulder.
            rearEnd=body['z']+11.8
            self.assertGreaterEqual(min(p['z'] for p in controls),rearEnd-.01)
            # There is a horizontal top panel from the end of the radius,
            # rather than an unsupported decorative curved sheet under knobs.
            flat=[(x,z) for x,y,z in vs if abs(y-58)<.055 and
                  body['z']+10.7<=z<=body['z']+19.0 and
                  body['x']+1.0<=x<=body['x']+body['w']-1.0]
            self.assertTrue(flat,'No structural deck where the rear roll meets controls')
            self.assertEqual(data['brandPosition'],'rear-center')
    def test_real_convex_rear_both_ends_and_exposed_front_both_ends(self):
        with tempfile.TemporaryDirectory() as t:
            data,vs=run(Path(t)/'stage','stage-piano')
            body=next(p for p in data['parts'] if p['type']=='body')
            bx,bw,bz=body['x'],body['w'],body['z']
            for xx in (bx+1.,bx+bw-1.):
                with self.subTest(x=xx):
                    points={(round(z,2),round(y,2)) for x,y,z in vs
                            if abs(x-xx)<.03 and bz+.7<=z<=bz+12.1 and 46.9<=y<=58.1}
                    self.assertGreater(len(points),30)
            src=(ROOT/'src/main.cpp').read_text()
            self.assertIn('MIDREATION_STAGE_PIANO_MOUNTING_SIDES_V4',src)
            self.assertIn('panelFront-5.5',src)
            self.assertIn('const double stageEdgeRoom=0.0',src)
    def test_classic_layout_is_not_modified_by_stage_radii(self):
        with tempfile.TemporaryDirectory() as t:
            c,_=run(Path(t)/'classic','classic')
            s,_=run(Path(t)/'stage','stage-piano')
            self.assertEqual(c['parts'],s['parts'])
            self.assertEqual((c['width'],c['depth']),(s['width'],s['depth']))

if __name__=='__main__':unittest.main(verbosity=2)
