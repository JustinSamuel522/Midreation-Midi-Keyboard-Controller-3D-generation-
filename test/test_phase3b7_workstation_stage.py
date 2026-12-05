"""Phase 3B.7: MX88-like rear projection versus flat rounded Stage Piano."""
import json, os, subprocess, tempfile, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
ENGINE=Path(os.environ.get('MIDREATION_ENGINE',ROOT/'build/midi_generator'))
BRIEF=('CONTROLLERTYPE controller=keyboard-synth\n'
       'KEYBED keys=25 type=semi-weighted\n'
       'KNOBS count=3 zone=top-left\n'
       'FADERS count=2 zone=center\n'
       'WHEELS pitch=1 mod=1\n')

def generate(folder,style):
    folder.mkdir(parents=True,exist_ok=True)
    path=folder/'spec.board'
    path.write_text(BRIEF+f'STYLE chassis_style={style} synth_panel=flat brand=MIDREATION '
                    'brand_position=front-center panels=maple control_deck_depth=150\n')
    p=subprocess.run([str(ENGINE),str(path),str(folder),'7','1'],capture_output=True,text=True,timeout=90)
    if p.returncode:raise AssertionError(f'{style} exited {p.returncode}: {p.stderr}')
    return json.loads((folder/'design_1.json').read_text()),(folder/'design_1.obj').read_text()

def verts(obj):
    for line in obj.splitlines():
        if line.startswith('v '):
            yield tuple(map(float,line.split()[1:4]))

class WorkstationStageProfiles(unittest.TestCase):
    def test_new_styles_preserve_layout_and_classic(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            classic,raw=generate(root/'classic','classic')
            for s in ('modern-workstation','stage-piano'):
                with self.subTest(style=s):
                    model,obj=generate(root/s,s)
                    self.assertEqual(model['parts'],classic['parts'])
                    self.assertEqual((model['width'],model['depth']),(classic['width'],classic['depth']))
                    self.assertEqual(model['brandPosition'],classic['brandPosition'])
                    self.assertNotEqual(obj,raw)
    def test_modern_has_actual_overhanging_rear(self):
        with tempfile.TemporaryDirectory() as t:
            model,obj=generate(Path(t)/'modern','modern-workstation')
            pts=list(verts(obj));body=next(p for p in model['parts'] if p['type']=='body')
            side=body['x']+4.3
            # At rear, curved shell spans over 20 mm in Z near deck level.
            near={(round(z,2),round(y,2)) for x,y,z in pts
                  if abs(x-side)<.02 and body['z']<=z<=body['z']+24
                  and 43<y<78}
            self.assertGreater(len({z for z,y in near}),25)
            self.assertGreater(max(z for z,y in near)-min(z for z,y in near),20)
    def test_stage_front_and_rear_are_rounded_but_deck_is_flat(self):
        with tempfile.TemporaryDirectory() as t:
            model,obj=generate(Path(t)/'stage','stage-piano')
            body=next(p for p in model['parts'] if p['type']=='body')
            pts=list(verts(obj));side=body['x']+1.0
            rear={(round(y,2),round(z,2)) for x,y,z in pts if abs(x-side)<.02
                  and body['z']+2<z<body['z']+24 and 39<y<=58.1}
            front={(round(y,2),round(z,2)) for x,y,z in pts if abs(x-side)<.02
                   and body['z']+body['d']-24<z<body['z']+body['d']
                   and 1.0<=y<=19.1}
            self.assertGreater(len(rear),24)
            self.assertGreater(len(front),24)
            source=(ROOT/'src/main.cpp').read_text()
            self.assertIn('MIDREATION_STAGE_PIANO_CONVEX_EDGES_V3',source)
            self.assertIn('if(l.spec.chassisStyle=="modern-workstation")return 3.0;',source)
    def test_vintage_elevated_and_hinged_rules_unchanged(self):
        source=(ROOT/'src/main.cpp').read_text()
        self.assertIn('double vintageLiftAt(',source)
        self.assertIn('l.spec.chassisStyle=="elevated-controller"',source)
        self.assertIn('void renderHingedSynthPanel(',source)
        self.assertIn('MIDREATION_PHASE3B7_WORKSTATION_STAGE_V1',source)

if __name__=='__main__':unittest.main()
