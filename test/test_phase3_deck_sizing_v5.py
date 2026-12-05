"""Phase 3A V5: independent keyboard control-deck sizing and finish trim."""
from pathlib import Path
import json, math, os, subprocess, tempfile, unittest

ROOT=Path(__file__).resolve().parents[1]
ENGINE=Path(os.environ.get('MIDREATION_ENGINE',str(ROOT/'build'/'midi_generator')))
BASE=('CONTROLLERTYPE controller=keyboard-synth\n'
      'KEYBED keys=61 type=semi-weighted\n'
      'KNOBS count=4 zone=center\n')

def gen(spec):
    with tempfile.TemporaryDirectory() as t:
        d=Path(t);(d/'input.board').write_text(spec,encoding='utf8')
        p=subprocess.run([str(ENGINE),str(d/'input.board'),str(d),'7','1'],
                         capture_output=True,text=True,timeout=90)
        if p.returncode:raise AssertionError(f'engine exit {p.returncode}: {p.stderr}')
        return json.loads((d/'design_1.json').read_text()),(d/'design_1.obj').read_bytes()

class DeckSizingV5Tests(unittest.TestCase):
    def test_auto_keeps_original_flat_obj_and_parts(self):
        baseline,obj1=gen(BASE)
        explicit,obj2=gen(BASE+'STYLE synth_panel=flat\n')
        self.assertEqual(baseline['parts'],explicit['parts'])
        self.assertEqual(obj1,obj2)
        self.assertEqual(baseline['controlDeck']['mode'],'auto')
        self.assertEqual(explicit['controlDeck']['mode'],'auto')

    def test_selected_usable_depth_is_real_for_flat_and_raised(self):
        for depth in (50,100,150,200,250):
            for mode in ('flat','hinged'):
                with self.subTest(depth=depth,mode=mode):
                    spec=BASE+f'STYLE synth_panel={mode} panel_angle=50 control_deck_depth={depth}\n'
                    model,_=gen(spec)
                    self.assertGreaterEqual(model['controlDeck']['actualUsableDepth'],depth-0.02)
                    self.assertEqual(model['controlDeck']['requestedUsableDepth'],depth)
                    self.assertEqual(model['controlDeck']['mode'],'selected')
                    self.assertEqual(sum(p['type']=='knob' for p in model['parts']),4)

    def test_same_deck_size_produces_same_layout_at_different_angles(self):
        for angle in (18,30,50):
            flat,_=gen(BASE+'STYLE synth_panel=flat control_deck_depth=210\n')
            raised,_=gen(BASE+f'STYLE synth_panel=hinged panel_angle={angle} control_deck_depth=210\n')
            self.assertEqual(flat['parts'],raised['parts'])
            self.assertAlmostEqual(flat['depth'],raised['depth'],places=3)

    def test_invalid_depth_and_fixed_dimension_conflicts(self):
        for spec in (BASE+'STYLE control_deck_depth=49\n',
                     BASE+'STYLE control_deck_depth=251\n',
                     BASE+'STYLE control_deck_depth=-9\n',
                     BASE+'BODY depth=300\nSTYLE control_deck_depth=210\n',
                     'CONTROLLERTYPE controller=board\nSTYLE control_deck_depth=150\n'):
            with self.subTest(spec=spec):
                with tempfile.TemporaryDirectory() as t:
                    d=Path(t);(d/'input.board').write_text(spec)
                    p=subprocess.run([str(ENGINE),str(d/'input.board'),str(d),'7','1'],
                                     capture_output=True,text=True,timeout=60)
                    self.assertNotEqual(p.returncode,0)

    def test_hinge_trim_only_affects_hinged_geometry(self):
        flat,a=gen(BASE+'STYLE control_deck_depth=210 synth_panel=flat\n')
        hinged,b=gen(BASE+'STYLE control_deck_depth=210 synth_panel=hinged panel_angle=50\n')
        self.assertEqual(flat['parts'],hinged['parts'])
        self.assertNotEqual(a,b)
        self.assertGreater(hinged['triangles'],flat['triangles'])

    def test_studio_has_presets_and_custom_visibility(self):
        html=(ROOT/'studio'/'index.html').read_text()
        self.assertIn('id="controlDeckSize"',html)
        self.assertIn('<option value="50">Compact — 50 mm</option>',html)
        self.assertIn('<option value="250">Extended — 250 mm</option>',html)
        self.assertIn('id="customControlDeckDepth" min="50" max="250"',html)
        self.assertIn('id="customControlDeckDepth"',html)
        self.assertIn("$('customControlDeckField').hidden=!custom",html)
        self.assertIn('control_deck_depth=${deckMM}',html)

if __name__=='__main__':unittest.main(verbosity=2)
