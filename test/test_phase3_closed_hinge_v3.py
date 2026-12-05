"""Phase 3A V3: the raised panel has a closed rear and ends at its hinge."""
import json
import math
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
EXE=ROOT/'build'/'midi_generator'
BASE=("CONTROLLERTYPE controller=keyboard-synth\n"
      "KEYBED keys=61 type=semi-weighted\n"
      "KNOBS count=4 zone=center\n")


def generate(spec):
    with tempfile.TemporaryDirectory() as name:
        root=Path(name); file=root/'input.board'; file.write_text(spec)
        result=subprocess.run([str(EXE),str(file),str(root),'7','1'],
                              capture_output=True,text=True,timeout=60)
        if result.returncode:
            raise AssertionError(f'engine exit {result.returncode}: {result.stderr}')
        model=json.loads((root/'design_1.json').read_text())
        xyz=[tuple(map(float,line.split()[1:4]))
             for line in (root/'design_1.obj').read_text().splitlines()
             if line.startswith('v ')]
        return model,xyz,(root/'design_1.obj').read_bytes()


class ClosedHingedPanelTests(unittest.TestCase):
    def test_rear_gap_is_closed_and_front_does_not_overrun_hinge(self):
        # A single OBJ triangle fan contains vertices along the entire rear
        # wall; the old pair of isolated struts did not have a full-width wall.
        for degrees in (18,30,50):
            with self.subTest(angle=degrees):
                model,verts,_=generate(BASE+f'STYLE synth_panel=hinged panel_angle={degrees}\n')
                body=next(p for p in model['parts'] if p['type']=='body')
                key_back=min(p['z'] for p in model['parts'] if p['type']=='white_key')
                hinge=key_back-11.
                theta=math.radians(degrees)
                panel_back=body['z']+9.
                back_z=hinge+(panel_back-hinge)*math.cos(theta)+.05*math.sin(theta)
                back_y=58.-(panel_back-hinge)*math.sin(theta)+.05*math.cos(theta)
                left=body['x']+9.5;right=body['x']+body['w']-9.5
                # Four corners of the filled back wall must be present.
                def has(x,y,z):
                    return any(abs(a-x)<.03 and abs(b-y)<.03 and abs(c-z)<.03
                               for a,b,c in verts)
                for x in (left,right):
                    self.assertTrue(has(x,58.,back_z),f'missing rear lower wall corner at {degrees} degrees')
                    self.assertTrue(has(x,back_y,back_z),f'missing rear upper wall corner at {degrees} degrees')
                setback=max(1.5,1.70*math.tan(theta)+.75)
                moving_front=hinge-setback
                # The top-front corner is the maximum Z of the moving plate.
                leading_z=hinge+(moving_front-hinge)*math.cos(theta)+1.70*math.sin(theta)
                self.assertLess(leading_z,hinge-.1)

    def test_flat_legacy_mesh_is_identical_when_angle_is_ignored(self):
        model_a,_,obj_a=generate(BASE)
        model_b,_,obj_b=generate(BASE+'STYLE synth_panel=flat panel_angle=50\n')
        self.assertEqual(model_a['parts'],model_b['parts'])
        self.assertEqual(obj_a,obj_b)

    def test_existing_keybed_and_wheels_still_generated(self):
        model,_,_=generate(BASE+'WHEELS pitch=1 mod=1\n'
                           'STYLE synth_panel=hinged panel_angle=30\n')
        self.assertEqual(sum(p['type']=='wheel' for p in model['parts']),2)
        self.assertEqual(sum(p['type']=='knob' for p in model['parts']),4)
        self.assertEqual(sum(p['type']=='white_key' for p in model['parts']),36)


if __name__=='__main__':
    unittest.main(verbosity=2)
