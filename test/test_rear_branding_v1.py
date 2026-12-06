"""Rear-face branding is opt-in, stays rear-left, and never edits existing mesh."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
ENGINE = Path(os.environ.get('MIDREATION_ENGINE', ROOT/'build/midi_generator'))

def generate(folder, kind, style, rear_brand, **options):
    folder.mkdir(parents=True, exist_ok=True)
    args = dict(color='black', brand='MIDREATION', labels='on', rear_io='standard',
                chassis_style=style, rear_brand=rear_brand)
    args.update(options)
    spec = 'CONTROLLERTYPE controller='+kind+'\n'
    if kind == 'keyboard-synth':
        spec += 'KEYBED keys=61 type=semi-weighted\nWHEELS pitch=1 mod=1\n'
    else:
        spec += 'BODY width=360 depth=200\n'
    spec += 'KNOBS count=3 zone=center\nSTYLE '+' '.join(f'{k}={v}' for k,v in args.items())+'\n'
    p = folder/'input.board'; p.write_text(spec)
    run = subprocess.run([str(ENGINE),str(p),str(folder),'7','1'],
                         capture_output=True,text=True,timeout=90)
    if run.returncode: raise AssertionError(run.stderr)
    model = json.loads((folder/'design_1.json').read_text())
    obj = (folder/'design_1.obj').read_text()
    # Vertices are consecutive triangle triplets, including material values.
    v = [s for s in obj.splitlines() if s.startswith('v ')]
    return model, obj, [tuple(v[i:i+3]) for i in range(0,len(v),3)]

class RearBranding(unittest.TestCase):
    def compare(self, root, kind, style, **options):
        m0, o0, a = generate(root/'off',kind,style,'off',**options)
        m1, o1, b = generate(root/'on',kind,style,'on',**options)
        self.assertFalse(m0['rearBrand'])
        self.assertTrue(m1['rearBrand'])
        self.assertTrue(m1['rearBrandRendered'],(kind,style,options))
        self.assertEqual(m0['parts'],m1['parts'])
        self.assertEqual((m0['width'],m0['depth']),(m1['width'],m1['depth']))
        # All original triangles must remain identical and in the same order.
        # The rear ink is inserted at the end of the body, before controls.
        j=0; extra=[]
        for t in b:
            if j<len(a) and t==a[j]:j+=1
            else:extra.append(t)
        self.assertEqual(j,len(a))
        self.assertGreater(len(extra),0)
        body=next(p for p in m1['parts'] if p['type']=='body')
        pts=[tuple(map(float,s.split()[1:4])) for t in extra for s in t]
        self.assertTrue(all(x>body['x']+body['w']*.5 for x,y,z in pts))
        self.assertGreater(max(y for x,y,z in pts)-min(y for x,y,z in pts),5.0)
        if style=='modern-workstation':
            self.assertTrue(all(z<body['z']-5.0 and y>42.0 for x,y,z in pts))
        self.assertIn('# MIDREATION_REAR_BRANDING_V1',o1)
        self.assertNotIn('# MIDREATION_REAR_BRANDING_V1',o0)

    def test_all_chassis_families(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            configs=[('keyboard-synth',s,{}) for s in ('classic','modern-workstation','vintage-synth','stage-piano','elevated-controller')]
            configs += [('keyboard-synth','classic',{'synth_panel':'hinged','panel_angle':30}),
                        ('board','classic',{}),('board','elevated-controller',{}),('foot','classic',{})]
            for i,(kind,style,opts) in enumerate(configs):
                with self.subTest(kind=kind,style=style,opts=opts):
                    self.compare(root/str(i),kind,style,**opts)

    def test_blank_brand_and_independent_toggle(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            m,o,_=generate(root/'blank','board','classic','on',brand='NONE')
            self.assertFalse(m['rearBrandRendered'])
            self.assertNotIn('# MIDREATION_REAR_BRANDING_V1',o)
            self.compare(root/'independent','keyboard-synth','modern-workstation',labels='off',rear_io='none')

    def test_studio_wiring(self):
        html=(ROOT/'studio/index.html').read_text()
        self.assertIn('id="rearBrand"',html)
        self.assertIn('rear_brand=${$(\'rearBrand\').checked?',html)
        self.assertIn('Tilted Angle Chassis',html)
        self.assertIn('value="hinged"',html)

if __name__=='__main__':unittest.main()
