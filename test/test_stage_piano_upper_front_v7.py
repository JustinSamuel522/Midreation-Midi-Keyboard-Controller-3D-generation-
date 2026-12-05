"""Stage V7: original lower nose restored, rounded upper shell on both sides."""
import tempfile, unittest, json, subprocess, os
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
ENGINE=Path(os.environ.get('MIDREATION_ENGINE',ROOT/'build/midi_generator'))

class StageUpperFront(unittest.TestCase):
    def test_stage_front_roll_is_yz_not_side_to_front(self):
        src=(ROOT/'src/main.cpp').read_text()
        self.assertIn('MIDREATION_STAGE_PIANO_VERTICAL_FRONT_V8',src)
        self.assertIn('void stagePianoTopFrontRoll(',src)
        self.assertIn('const double podEnd=min(z+d-4.5,keyFront+6.0);',src)
        self.assertIn('const double jointEnd=min(z+d-4.8,keyFront+6.5);',src)
        self.assertNotIn('const double stagePodRadius=',src)
        self.assertIn('10.0,2.0,shade(c,1.10));',src)

    def test_unaffected_family_and_existing_parts(self):
        brief=('CONTROLLERTYPE controller=keyboard-synth\n'
               'STYLE chassis_style={style} synth_panel=flat control_deck_depth=200\n'
               'KEYBED keys=37 type=semi-weighted\n'
               'WHEELS pitch=1 mod=1\n'
               'KNOBS count=6 zone=top-left\n')
        with tempfile.TemporaryDirectory() as td:
            saved=[]
            for style in ('classic','stage-piano'):
                work=Path(td)/style
                work.mkdir()
                board=work/'test.board';board.write_text(brief.format(style=style))
                proc=subprocess.run([str(ENGINE),str(board),str(work),'7','1'],
                                    capture_output=True,text=True,timeout=90)
                self.assertEqual(proc.returncode,0,proc.stderr)
                saved.append(json.loads((work/'design_1.json').read_text()))
            self.assertEqual(saved[0]['parts'],saved[1]['parts'])
            self.assertEqual(saved[0]['width'],saved[1]['width'])
            self.assertEqual(saved[0]['depth'],saved[1]['depth'])

if __name__=='__main__':unittest.main(verbosity=2)
