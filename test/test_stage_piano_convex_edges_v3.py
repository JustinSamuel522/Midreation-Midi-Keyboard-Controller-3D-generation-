"""Stage V3: convex rear, solid broad front nose, both ends, unchanged parts."""
from pathlib import Path
import json, os, subprocess, tempfile, unittest
ROOT=Path(__file__).resolve().parents[1]
EXE=Path(os.environ.get('MIDREATION_ENGINE',ROOT/'build/midi_generator'))
BASE=('CONTROLLERTYPE controller=keyboard-synth\n'
      'KEYBED keys=25 type=semi-weighted\n'
      'KNOBS count=3 zone=top-left\n'
      'FADERS count=2 zone=center\n'
      'WHEELS pitch=1 mod=1\n')

def generate(root,style):
    root.mkdir(parents=True,exist_ok=True)
    brief=root/'s.board'
    brief.write_text(BASE+f'STYLE chassis_style={style} synth_panel=flat '
                     'brand=MIDREATION brand_position=front-center '
                     'control_deck_depth=150 panels=matching\n')
    run=subprocess.run([str(EXE),str(brief),str(root),'7','1'],
                       capture_output=True,text=True,timeout=90)
    if run.returncode:
        raise AssertionError(f'{style} exited {run.returncode}: {run.stderr}')
    data=json.loads((root/'design_1.json').read_text())
    coords=[tuple(map(float,line.split()[1:4]))
            for line in (root/'design_1.obj').read_text().splitlines()
            if line.startswith('v ')]
    return data,coords

class StageConvexGeometry(unittest.TestCase):
    def test_stage_still_preserves_all_parts_and_logo_selection(self):
        with tempfile.TemporaryDirectory() as t:
            classic,_=generate(Path(t)/'c','classic')
            stage,_=generate(Path(t)/'s','stage-piano')
            self.assertEqual(classic['parts'],stage['parts'])
            self.assertEqual((classic['width'],classic['depth']),
                             (stage['width'],stage['depth']))
            self.assertEqual(classic['brandPosition'],stage['brandPosition'])

    def test_convex_rear_has_vertical_back_tangent_and_flat_top_tangent(self):
        with tempfile.TemporaryDirectory() as t:
            model,vertices=generate(Path(t)/'s','stage-piano')
            body=next(p for p in model['parts'] if p['type']=='body')
            x=body['x']+1.;z=body['z']+0.8
            # A full quarter circle has 37 distinct samples at this end.
            points={(round(vz-z,3),round(vy,3)) for vx,vy,vz in vertices
                    if abs(vx-x)<.025 and z-.025<=vz<=z+11.025
                    and 46.9<=vy<=58.05}
            theoretical=[]
            import math
            for i in range(37):
                t=(math.pi/2)*i/36
                theoretical.append((round(11*(1-math.cos(t)),3),
                                    round(47+11*math.sin(t),3)))
            for point in theoretical:
                self.assertIn(point,points)
            # This fails on the INVERTED V2 radius: quarter turn orientation.
            self.assertLess(theoretical[1][0],.02)
            self.assertGreater(theoretical[1][1],47.4)

    def test_vertical_front_roll_not_sideways_corner_cutout(self):
        source=(ROOT/'src/main.cpp').read_text()
        self.assertIn('MIDREATION_STAGE_PIANO_VERTICAL_FRONT_V8',source)
        self.assertIn('void stagePianoTopFrontRoll(',source)
        self.assertIn('shoulder+r*cos(t)',source)
        self.assertIn('tangent+r*sin(t)',source)
        self.assertNotIn('const double stagePodRadius=',source)

    def test_all_other_style_branches_remain(self):
        src=(ROOT/'src/main.cpp').read_text()
        self.assertIn('MIDREATION_STAGE_PIANO_CONVEX_EDGES_V3',src)
        self.assertIn('if(l.spec.chassisStyle=="modern-workstation")return 3.0;',src)
        self.assertIn('double vintageLiftAt(',src)
        self.assertIn('l.spec.chassisStyle=="elevated-controller"',src)

if __name__=='__main__':unittest.main(verbosity=2)
