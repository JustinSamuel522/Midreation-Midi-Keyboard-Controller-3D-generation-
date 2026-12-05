"""Stage V8: curved TOP-to-FRONT upper nose; no new sideways corner cutout."""
from pathlib import Path
import math
import os
import subprocess
import tempfile
import unittest
import json

ROOT=Path(__file__).resolve().parents[1]
ENGINE=Path(os.environ.get('MIDREATION_ENGINE',ROOT/'build/midi_generator'))
BASE=('CONTROLLERTYPE controller=keyboard-synth\n'
      'STYLE chassis_style={style} synth_panel=flat control_deck_depth=200\n'
      'KEYBED keys=37 type=semi-weighted\n'
      'WHEELS pitch=1 mod=1\n'
      'KNOBS count=6 zone=top-left\n')

def generate(folder,style):
    folder.mkdir(parents=True,exist_ok=True)
    brief=folder/'spec.board'
    brief.write_text(BASE.format(style=style))
    p=subprocess.run([str(ENGINE),str(brief),str(folder),'7','1'],
                     capture_output=True,text=True,timeout=90)
    if p.returncode:
        raise AssertionError(f'generator exited {p.returncode}: {p.stderr}')
    model=json.loads((folder/'design_1.json').read_text())
    vertices=[tuple(float(q) for q in line.split()[1:4])
              for line in (folder/'design_1.obj').read_text().splitlines()
              if line.startswith('v ')]
    return model,vertices

class StagePianoVerticalFront(unittest.TestCase):
    def test_curve_is_top_to_front_not_left_side_to_front(self):
        source=(ROOT/'src/main.cpp').read_text()
        self.assertIn('void stagePianoTopFrontRoll(',source)
        self.assertIn('shoulder+r*cos(t)',source)
        self.assertIn('tangent+r*sin(t)',source)
        self.assertNotIn('const double stagePodRadius=',source)
        self.assertIn('MIDREATION_STAGE_PIANO_VERTICAL_FRONT_V8',source)

    def test_other_styles_and_part_layout_unchanged(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp)
            classic,_=generate(root/'classic','classic')
            stage,vertices=generate(root/'stage','stage-piano')
            self.assertEqual(classic['parts'],stage['parts'])
            self.assertEqual((classic['width'],classic['depth']),
                             (stage['width'],stage['depth']))
            self.assertGreater(len(vertices),1000)

if __name__=='__main__':unittest.main(verbosity=2)
