"""Phase 3A V2: flat keyboards keep the original control area; hinged panels expand it."""
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
EXE = ROOT / 'build' / 'midi_generator'
BASE = ('CONTROLLERTYPE controller=keyboard-synth\n'
        'KEYBED keys=61 type=semi-weighted\n'
        'KNOBS count=4 zone=top\n')


def generate(lines):
    with tempfile.TemporaryDirectory() as t:
        folder=Path(t)
        src=folder/'input.board'
        src.write_text(lines,encoding='utf8')
        p=subprocess.run([str(EXE),str(src),str(folder),'7','1'],
                         capture_output=True,text=True,timeout=50)
        if p.returncode: raise AssertionError(p.stderr)
        return json.loads((folder/'design_1.json').read_text()),               (folder/'design_1.obj').read_bytes()


class Phase3ControlSpaceTests(unittest.TestCase):
    def test_flat_geometry_remains_identical_for_default_and_explicit_angle(self):
        a,obj_a=generate(BASE)
        b,obj_b=generate(BASE+'STYLE synth_panel=flat panel_angle=18\n')
        c,obj_c=generate(BASE+'STYLE synth_panel=flat panel_angle=50\n')
        self.assertEqual(a['depth'],280)
        self.assertEqual(a['parts'],b['parts'])
        self.assertEqual(b['parts'],c['parts'])
        self.assertEqual(obj_a,obj_b)
        self.assertEqual(obj_b,obj_c)

    def test_hinged_mode_preserves_control_room_without_angle_growth(self):
        flat,_=generate(BASE)
        raised,_=generate(BASE+'STYLE synth_panel=hinged panel_angle=30\n')
        steep,_=generate(BASE+'STYLE synth_panel=hinged panel_angle=50\n')
        self.assertEqual(raised['depth'],flat['depth'])
        self.assertEqual(steep['depth'],flat['depth'])
        self.assertEqual(raised['parts'],flat['parts'])
        self.assertEqual(steep['parts'],flat['parts'])
        for model in (flat,raised,steep):
            self.assertEqual(sum(p['type']=='knob' for p in model['parts']),4)
        # Larger, multi-bank designs retain their requested control counts.
        rich=BASE+'FADERS count=4 zone=center\nBUTTONS regular=4 zone=left\n'
        large,_=generate(rich+'STYLE synth_panel=hinged panel_angle=30\n')
        self.assertEqual(sum(p['type']=='fader' for p in large['parts']),4)
        self.assertEqual(sum(p['type']=='knob' for p in large['parts']),4)

    def test_explicit_depth_remains_fixed(self):
        a,_=generate(BASE+'BODY depth=380\nSTYLE synth_panel=hinged panel_angle=50\n')
        self.assertEqual(a['depth'],380)

    def test_studio_hides_and_disables_flat_angle_input(self):
        html=(ROOT/'studio'/'index.html').read_text()
        self.assertIn('id="panelAngleField" hidden',html)
        self.assertIn("$('panelAngle').disabled=!hinged",html)
        self.assertIn("$('panelAngleField').hidden=!hinged",html)
        self.assertIn("$('synthPanel').value==='hinged'?` panel_angle=",html)

if __name__=='__main__':
    unittest.main(verbosity=2)
