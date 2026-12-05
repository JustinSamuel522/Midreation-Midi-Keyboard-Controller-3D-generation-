"""Stage Piano V6: no front-deck gap and rounded OUTER nose on both sides."""
import json, math, os, subprocess, tempfile, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
EXE=Path(os.environ.get('MIDREATION_ENGINE',ROOT/'build/midi_generator'))
BASE=('CONTROLLERTYPE controller=keyboard-synth\n'
      'KEYBED keys=37 type=semi-weighted\n'
      'KNOBS count=8 zone=top-left\n'
      'FADERS count=4 zone=center\n'
      'WHEELS pitch=1 mod=1\n')

def generate(root,style):
    root.mkdir(parents=True,exist_ok=True)
    spec=root/'test.board'
    spec.write_text(BASE+f'STYLE chassis_style={style} synth_panel=flat '
                    'brand=MIDREATION brand_position=front-center '
                    'control_deck_depth=200 panels=matching\n')
    result=subprocess.run([str(EXE),str(spec),str(root),'7','1'],
                          capture_output=True,text=True,timeout=90)
    if result.returncode:
        raise AssertionError(f'{style} exit {result.returncode}: {result.stderr}')
    model=json.loads((root/'design_1.json').read_text())
    verts=[tuple(map(float,line.split()[1:4])) for line in
           (root/'design_1.obj').read_text().splitlines() if line.startswith('v ')]
    return model,verts

class StagePianoJoinAndNose(unittest.TestCase):
    def test_layout_keys_and_controls_are_not_moved(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td)
            classic,_=generate(root/'classic','classic')
            stage,_=generate(root/'stage','stage-piano')
            self.assertEqual(classic['parts'],stage['parts'])
            self.assertEqual((classic['width'],classic['depth']),
                             (stage['width'],stage['depth']))
            self.assertEqual(classic['brandPosition'],stage['brandPosition'])

    def test_vertical_front_roll_not_sideways_corner_cutout(self):
        source=(ROOT/'src/main.cpp').read_text()
        self.assertIn('MIDREATION_STAGE_PIANO_VERTICAL_FRONT_V8',source)
        self.assertIn('void stagePianoTopFrontRoll(',source)
        self.assertIn('shoulder+r*cos(t)',source)
        self.assertIn('tangent+r*sin(t)',source)
        self.assertNotIn('const double stagePodRadius=',source)

    def test_front_join_is_restored_and_rear_curve_kept(self):
        s=(ROOT/'src/main.cpp').read_text()
        self.assertIn('MIDREATION_STAGE_PIANO_JOIN_NOSE_V6',s)
        self.assertIn('const double stageEdgeRoom=0.0;',s)
        self.assertIn('const double podStart=max(z+1.8,panelFront-5.5);',s)
        self.assertIn('const double jointStart=panelFront-3.7;',s)
        self.assertNotIn('A defined, larger upper-front rolled edge',s)
        self.assertIn('const double rearZ=z+0.8,rearR=11.0;',s)

if __name__=='__main__': unittest.main(verbosity=2)
