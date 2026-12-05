"""Phase 3A V4: ergonomics and projected-hinge-back enclosure regressions."""
import json, math, os, subprocess, tempfile, unittest
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
EXE=Path(os.environ.get('MIDREATION_ENGINE',str(ROOT/'build'/'midi_generator')))
BASE=('CONTROLLERTYPE controller=keyboard-synth\n'
      'KEYBED keys=61 type=semi-weighted\n')
DENSE=('KNOBS count=8 zone=top\n'
       'FADERS count=8 zone=center\n'
       'BUTTONS regular=8 zone=right\n')


def generate(spec):
    with tempfile.TemporaryDirectory() as t:
        d=Path(t);file=d/'in.board';file.write_text(spec)
        p=subprocess.run([str(EXE),str(file),str(d),'7','1'],capture_output=True,text=True,timeout=90)
        if p.returncode:raise AssertionError('Engine exited %s: %s'%(p.returncode,p.stderr))
        model=json.loads((d/'design_1.json').read_text())
        xyz=[tuple(map(float,l.split()[1:4])) for l in (d/'design_1.obj').read_text().splitlines() if l.startswith('v ')]
        return model,xyz,(d/'design_1.obj').read_bytes()


class Phase3SpaceHingeV4Tests(unittest.TestCase):
    def test_original_flat_default_and_explicit_flat_match_byte_for_byte(self):
        flat,_,a=generate(BASE+'KNOBS count=4 zone=center\n')
        explicit,_,b=generate(BASE+'KNOBS count=4 zone=center\nSTYLE synth_panel=flat panel_angle=50\n')
        self.assertEqual(flat['depth'],280)
        self.assertEqual(flat['parts'],explicit['parts'])
        self.assertEqual(a,b)

    def test_flat_dense_keyboards_get_real_control_deck_space(self):
        model,_,_=generate(BASE+DENSE)
        self.assertGreaterEqual(model['depth']-165.5-20.,175.-.01)
        for typ,count in [('knob',8),('fader',8),('button',8)]:
            self.assertEqual(sum(p['type']==typ for p in model['parts']),count)
        self.assertGreaterEqual(model['depth'],360.)

    def test_hinged_has_same_usability_not_artificial_extra_depth(self):
        flat,_,_=generate(BASE+DENSE)
        for angle in (18,30,50):
            with self.subTest(angle=angle):
                raised,_,_=generate(BASE+DENSE+f'STYLE synth_panel=hinged panel_angle={angle}\n')
                self.assertAlmostEqual(raised['depth'],flat['depth'],places=3)
                self.assertEqual(raised['parts'],flat['parts'])

    def test_rear_body_follows_actual_projected_lid_edge(self):
        for angle in (18,30,50):
            with self.subTest(angle=angle):
                model,pts,_=generate(BASE+'KNOBS count=4 zone=center\n'
                                      +f'STYLE synth_panel=hinged panel_angle={angle}\n')
                body=next(p for p in model['parts'] if p['type']=='body')
                back=min(p['z'] for p in model['parts'] if p['type']=='white_key')
                pivot=back-11.
                rear=pivot+(body['z']+9.-pivot)*math.cos(math.radians(angle))+.05*math.sin(math.radians(angle))
                # Lowest solid of the instrument must begin immediately behind
                # the MOVING plate's actual projected rear edge, not body z=0.
                self.assertGreater(rear,body['z']+10.)
                self.assertGreaterEqual(min(z for x,y,z in pts),rear-1.25)
                self.assertLess(min(z for x,y,z in pts),rear+.20)

    def test_fixed_body_depth_and_non_keyboard_remain_unchanged(self):
        base=BASE+DENSE+'BODY depth=405\n'
        m,_,_=generate(base+'STYLE synth_panel=hinged panel_angle=50\n')
        self.assertEqual(m['depth'],405)
        original,_,a=generate('CONTROLLERTYPE controller=board\nKNOBS count=6\n')
        untouched,_,b=generate('CONTROLLERTYPE controller=board\nKNOBS count=6\nSTYLE synth_panel=flat panel_angle=50\n')
        self.assertEqual(a,b)
        self.assertEqual(original['parts'],untouched['parts'])

if __name__=='__main__': unittest.main(verbosity=2)
