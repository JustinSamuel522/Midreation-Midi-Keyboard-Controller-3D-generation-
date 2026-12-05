"""Phase 3B.5 — architectural shapes, deck/brand alignment, and options."""
from pathlib import Path
import json, os, subprocess, tempfile, unittest
ROOT=Path(__file__).resolve().parents[1]
EXE=Path(os.environ.get('MIDREATION_ENGINE',ROOT/'build/midi_generator'))
BASE=('CONTROLLERTYPE controller=keyboard-synth\n'
      'KEYBED keys=37 type=unweighted\n'
      'KNOBS count=3 zone=top-left\nFADERS count=3 zone=center\n'
      'PADS count=4 zone=right\nWHEELS pitch=1 mod=1\n')

def generate(root,style='classic',elevation='medium',panel='flat',extra=''):
    root.mkdir(parents=True,exist_ok=True)
    board=root/'design.board'
    board.write_text(BASE+f'STYLE chassis_style={style} deck_elevation={elevation} '
                     f'synth_panel={panel} panels=maple control_deck_depth=160 '
                     'brand=MIDREATION brand_position=front-center '+extra+'\n')
    run=subprocess.run([str(EXE),str(board),str(root),'7','1'],
                       capture_output=True,text=True,timeout=100)
    if run.returncode:raise AssertionError(f'{style}/{elevation}: exit {run.returncode}: {run.stderr}')
    obj=(root/'design_1.obj').read_text()
    return json.loads((root/'design_1.json').read_text()),obj

def sample_control_height(model,obj):
    # Find the highest control triangles in the first encoder's footprint.
    p=next(p for p in model['parts'] if p['type']=='knob')
    heights=[]
    for s in obj.splitlines():
        if not s.startswith('v '):continue
        v=s.split()
        x,y,z=float(v[1]),float(v[2]),float(v[3])
        if p['x']-5<x<p['x']+p['w']+5 and p['z']-6<z<p['z']+p['d']+6:
            if 55<y<160:heights.append(y)
    if not heights:raise AssertionError('No knob-area vertices detected')
    return max(heights)

class ArchitectureTests(unittest.TestCase):
    def test_classic_default_and_explicit_style_are_byte_identical(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            model,obj=generate(root/'classic-explicit','classic',panel='flat')
            folder=root/'classic-default';folder.mkdir()
            source=folder/'design.board'
            source.write_text(BASE+'STYLE synth_panel=flat panels=maple '
                              'control_deck_depth=160 brand=MIDREATION '
                              'brand_position=front-center\n')
            p=subprocess.run([str(EXE),str(source),str(folder),'7','1'],
                   capture_output=True,text=True,timeout=90)
            self.assertEqual(p.returncode,0,p.stderr)
            self.assertEqual(obj,(folder/'design_1.obj').read_text())
            other=json.loads((folder/'design_1.json').read_text())
            self.assertEqual(model['parts'],other['parts'])

    def test_distinct_deck_profiles_preserve_layout_and_wheels(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            classic,base=generate(root/'classic')
            baseline=sample_control_height(classic,base)
            modern,obj=generate(root/'modern','modern-workstation')
            vintage,vobj=generate(root/'vintage','vintage-synth')
            stage,sobj=generate(root/'stage','stage-piano')
            for m in (modern,vintage,stage):
                self.assertEqual(classic['parts'],m['parts'])
                self.assertEqual(classic['width'],m['width'])
                self.assertEqual(classic['depth'],m['depth'])
            self.assertGreater(sample_control_height(modern,obj),baseline+.8)
            self.assertLess(sample_control_height(modern,obj),baseline+15)
            self.assertGreater(sample_control_height(vintage,vobj),baseline+.8)
            self.assertLess(sample_control_height(vintage,vobj),baseline+22)
            self.assertAlmostEqual(sample_control_height(stage,sobj),baseline,places=4)
            self.assertNotEqual(base,sobj,'Stage needs real rounded rear geometry')
            self.assertIn('brandPosition',vintage)

    def test_modern_workstation_has_rounded_tapered_outer_cheeks(self):
        # Rebuilds the entire OBJ, then probes geometry at the leftmost outer
        # cheek plane, away from controls, wheels and printed labels.
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            classic,base=generate(root/'classic')
            modern,obj=generate(root/'modern','modern-workstation')
            self.assertEqual(classic['parts'],modern['parts'])
            self.assertNotEqual(base,obj)
            left=min(p['x'] for p in modern['parts'] if p['type']=='body')
            side=[]
            for line in obj.splitlines():
                if not line.startswith('v '):continue
                parts=line.split()
                x,y,z=map(float,parts[1:4])
                if abs(x-(left+.55))<.03 and y>20.:
                    side.append((z,y))
            self.assertGreater(len(side),15,'Modern side cheek missing')
            self.assertGreater(max(y for _,y in side)-min(y for _,y in side),15.,
                               'MX88-style side profile must taper in height')
            self.assertGreater(len({round(z,1) for z,y in side if y>32.}),8,
                               'Rounded rear shoulder must have a curved profile')

    def test_elevations_are_distinct_real_control_and_deck_heights(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d);ys=[];model=None
            for amount in ('low','medium','high'):
                m,obj=generate(root/amount,'elevated-controller',amount)
                self.assertEqual(m['deckElevation'],amount)
                ys.append(sample_control_height(m,obj))
                if model is not None:self.assertEqual(model['parts'],m['parts'])
                model=m
            self.assertGreater(ys[1]-ys[0],9)
            self.assertGreater(ys[2]-ys[1],13)

    def test_nonclassic_hinges_invalid_and_classic_still_valid(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            for style in ('modern-workstation','vintage-synth','stage-piano',
                          'elevated-controller'):
                with self.subTest(style=style):
                    p=root/(style+'.board')
                    p.write_text(BASE+f'STYLE chassis_style={style} synth_panel=hinged\n')
                    proc=subprocess.run([str(EXE),str(p),str(root),'7','1'],
                         capture_output=True,text=True,timeout=45)
                    self.assertNotEqual(proc.returncode,0)
                    self.assertIn('hinged',proc.stderr.lower())
            m,_=generate(root/'classic-hinge','classic',panel='hinged')
            self.assertEqual(m['synthPanel'],'hinged')

    def test_old_minimal_alias_and_board_support(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d);p=root/'old.board'
            p.write_text('CONTROLLERTYPE controller=board\nKNOBS count=2\n'
                         'STYLE chassis_style=minimal-controller deck_elevation=high\n')
            r=subprocess.run([str(EXE),str(p),str(root),'7','1'],
                             capture_output=True,text=True,timeout=60)
            self.assertEqual(r.returncode,0,r.stderr)
            m=json.loads((root/'design_1.json').read_text())
            self.assertEqual(m['chassisStyle'],'elevated-controller')
            self.assertEqual(m['deckElevation'],'high')

    def test_studio_rules_and_legacy_manufacturing(self):
        html=(ROOT/'studio/index.html').read_text()
        cpp=(ROOT/'src/main.cpp').read_text()
        for value in ('modern-workstation','vintage-synth','stage-piano','elevated-controller'):
            self.assertIn(f'value="{value}"',html)
        self.assertNotIn('value="minimal-controller"',html)
        self.assertIn('id="deckElevation"',html)
        self.assertIn('updateChassisArchitectureUI',html)
        self.assertIn('MIDREATION_PHASE3B5_ARCHITECTURES_V1',cpp)
        self.assertIn('void renderPrintedLabels(',cpp)
        self.assertIn('MX88-inspired side/back profile',cpp)
        self.assertIn('void renderPhase3CManufacture(',cpp)
        self.assertNotIn('id="precisionManufacture"',html)

if __name__=='__main__':unittest.main()
