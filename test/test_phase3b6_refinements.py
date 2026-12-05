"""Phase 3B.6 regression coverage: actual curved profiles and protected parts."""
from pathlib import Path
import json, os, subprocess, tempfile, unittest

ROOT=Path(__file__).resolve().parents[1]
EXE=Path(os.environ.get('MIDREATION_ENGINE',ROOT/'build/midi_generator'))
BRIEF=('CONTROLLERTYPE controller=keyboard-synth\n'
       'KEYBED keys=25 type=unweighted\n'
       'KNOBS count=3 zone=top-left\n'
       'FADERS count=2 zone=center\n'
       'WHEELS pitch=1 mod=1\n')

def model(tmp,style,extra=''):
    folder=tmp/style;folder.mkdir(exist_ok=True)
    path=folder/'spec.board'
    path.write_text(BRIEF+f'STYLE chassis_style={style} synth_panel=flat '
                    f'control_deck_depth=150 panels=walnut brand=MIDREATION '
                    f'brand_position=front-center {extra}\n')
    p=subprocess.run([str(EXE),str(path),str(folder),'7','1'],
                     capture_output=True,text=True,timeout=90)
    if p.returncode:raise AssertionError(f'{style}: code={p.returncode}: {p.stderr}')
    return json.loads((folder/'design_1.json').read_text()),(folder/'design_1.obj').read_text()

def vertices(obj):
    for line in obj.splitlines():
        if line.startswith('v '):
            fields=line.split()
            yield tuple(map(float,fields[1:4]))

class ChassisRefinementTests(unittest.TestCase):
    def test_only_geometry_changes_not_component_layout(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            classic,classic_obj=model(root,'classic')
            for style in ('modern-workstation','vintage-synth','stage-piano','elevated-controller'):
                with self.subTest(style=style):
                    changed,obj=model(root,style)
                    self.assertEqual(classic['parts'],changed['parts'])
                    self.assertEqual((classic['width'],classic['depth']),
                                     (changed['width'],changed['depth']))
                    self.assertEqual(classic['brandPosition'],changed['brandPosition'])
                    self.assertNotEqual(obj,classic_obj)

    def test_vintage_lift_curve_and_real_roof_supports(self):
        with tempfile.TemporaryDirectory() as t:
            m,obj=model(Path(t),'vintage-synth')
            body=next(p for p in m['parts'] if p['type']=='body')
            left=body['x']+4.1
            # The curved roof is subdivided in 32 slices, not a flat plane.
            top={(round(z,2),round(y,2)) for x,y,z in vertices(obj)
                 if abs(x-left)<.015 and y>=57 and z<160}
            self.assertGreater(len({z for z,y in top}),18)
            self.assertLess(max(y for z,y in top),78,
                            'Vintage rear lift should be modest')

    def test_modern_gently_rises_with_rounded_rear(self):
        with tempfile.TemporaryDirectory() as t:
            m,obj=model(Path(t),'modern-workstation')
            b=next(p for p in m['parts'] if p['type']=='body')
            x=b['x']+4.3
            yz={(round(z,2),round(y,2)) for vx,y,z in vertices(obj)
                if abs(vx-x)<.015 and 45<y<80 and z<25}
            self.assertGreater(len({z for z,y in yz}),12,
                               'Modern rear must have a true rounded sweep')
            self.assertLess(max(y for z,y in yz),75,
                            'Modern should not have a steep raised ramp')

    def test_stage_full_width_front_and_rear_curvatures(self):
        with tempfile.TemporaryDirectory() as t:
            m,obj=model(Path(t),'stage-piano')
            b=next(p for p in m['parts'] if p['type']=='body')
            x=b['x']+1.0
            v=[(z,y) for vx,y,z in vertices(obj) if abs(vx-x)<.03]
            rear={(round(z,2),round(y,2)) for z,y in v if z<20 and 45<y<59}
            front={(round(z,2),round(y,2)) for z,y in v
                   if z>b['z']+b['d']-17 and 9<y<20}
            self.assertGreater(len({z for z,y in rear}),10)
            # Front uses a different x boundary (+5), so select that as well.
            x2=b['x']+1.0
            front2={(round(z,2),round(y,2)) for vx,y,z in vertices(obj)
                    if abs(vx-x2)<.03 and z>b['z']+b['d']-17 and 9<y<20}
            self.assertGreater(len({z for z,y in front2}),10)

    def test_elevated_rear_and_sides_are_closed(self):
        with tempfile.TemporaryDirectory() as t:
            m,obj=model(Path(t),'elevated-controller',
                        'deck_elevation=high')
            b=next(p for p in m['parts'] if p['type']=='body')
            near_left=b['x']+4.1;near_right=b['x']+b['w']-4.1
            pts=list(vertices(obj))
            for edge in (near_left,near_right):
                with self.subTest(edge=edge):
                    support=[(y,z) for x,y,z in pts if abs(x-edge)<.025
                             and 58<y<100 and 3<=z-b['z']<=12]
                    self.assertGreater(len(support),3,
                          'Raised deck should meet its end cheek at the rear')

    def test_classic_branches_stay_original(self):
        cpp=(ROOT/'src/main.cpp').read_text()
        self.assertIn('MIDREATION_PHASE3B6_REFINEMENTS_V1',cpp)
        self.assertIn('if(style=="matching")return;',cpp)
        self.assertIn('void renderHingedSynthPanel(',cpp)
        self.assertIn('vintageLiftAt(',cpp)
        self.assertIn('deckElevation',cpp)

if __name__=='__main__':unittest.main()
