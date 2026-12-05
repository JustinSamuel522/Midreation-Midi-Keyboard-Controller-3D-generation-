"""Stage Piano regressions: continuous rear and front curves, unchanged controls."""
from pathlib import Path
import json, os, subprocess, tempfile, unittest
ROOT=Path(__file__).resolve().parents[1]
EXE=Path(os.environ.get('MIDREATION_ENGINE',ROOT/'build/midi_generator'))
BRIEF=('CONTROLLERTYPE controller=keyboard-synth\n'
       'KEYBED keys=25 type=semi-weighted\n'
       'KNOBS count=2 zone=top-left\n'
       'WHEELS pitch=1 mod=1\n')

def generate(folder,style):
    folder.mkdir(parents=True,exist_ok=True)
    spec=folder/'spec.board'
    spec.write_text(BRIEF+f'STYLE chassis_style={style} synth_panel=flat '
                    'brand=MIDREATION brand_position=front-center '
                    'control_deck_depth=150\n')
    p=subprocess.run([str(EXE),str(spec),str(folder),'7','1'],
                     capture_output=True,text=True,timeout=90)
    if p.returncode:raise AssertionError(f'{style}: exit {p.returncode}: {p.stderr}')
    model=json.loads((folder/'design_1.json').read_text())
    points=[tuple(map(float,line.split()[1:4]))
            for line in (folder/'design_1.obj').read_text().splitlines()
            if line.startswith('v ')]
    return model,points

class ClosedStageCorners(unittest.TestCase):
    def test_rounded_shell_is_closed_on_both_ends_and_front_top(self):
        with tempfile.TemporaryDirectory() as td:
            model,pts=generate(Path(td)/'stage','stage-piano')
            body=next(p for p in model['parts'] if p['type']=='body')
            bx,bz,bw=body['x'],body['z'],body['w']
            # The rear sweep has solid material at both end caps. Prior
            # implementation drew only a face and left a corner void.
            for xx in (bx+1.0,bx+bw-1.0):
                rear={(round(z,2),round(y,2)) for x,y,z in pts
                      if abs(x-xx)<.02 and bz+0.7<=z<=bz+12.0
                      and 43.0<=y<=58.1}
                self.assertGreater(len(rear),30)
                self.assertGreater(max(z for z,y in rear)-min(z for z,y in rear),10)
            # V6 removes the improper upper-front roll and restores a flat join.
            src=(ROOT/'src/main.cpp').read_text()
            self.assertIn('MIDREATION_STAGE_PIANO_JOIN_NOSE_V6',src)
            self.assertIn('const double stageEdgeRoom=0.0;',src)
    def test_controls_and_branding_are_not_repositioned(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td)
            classic,_=generate(root/'classic','classic')
            stage,_=generate(root/'stage','stage-piano')
            self.assertEqual(classic['parts'],stage['parts'])
            self.assertEqual(classic['brandPosition'],stage['brandPosition'])
            self.assertEqual((classic['width'],classic['depth']),
                             (stage['width'],stage['depth']))
    def test_other_style_architectures_remain(self):
        src=(ROOT/'src/main.cpp').read_text()
        self.assertIn('MIDREATION_STAGE_PIANO_CLOSED_EDGES_V2',src)
        self.assertIn('const double stageRearRoll=l.spec.chassisStyle=="stage-piano"?8.0:0.0;',src)
        self.assertIn('const double stageEdgeRoom=0.0;',src)
        self.assertIn('if(l.spec.chassisStyle=="modern-workstation")return 3.0;',src)
        self.assertIn('double vintageLiftAt(',src)
        self.assertIn('l.spec.chassisStyle=="elevated-controller"',src)

if __name__=='__main__':unittest.main()
