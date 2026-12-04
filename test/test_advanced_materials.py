"""Phase 2B integration regressions, including geometry on both end panels."""
from pathlib import Path
import json, os, subprocess, tempfile, unittest
ROOT=Path(__file__).resolve().parents[1]
ENGINE=Path(os.environ.get('MIDREATION_ENGINE',str(ROOT/'build/midi_generator')))

def generate(style,kind='keyboard-synth',wheels=True):
    with tempfile.TemporaryDirectory() as t:
        p=Path(t);spec=p/'input.board'
        spec.write_text('CONTROLLERTYPE controller='+kind+'\n'+('KEYBED keys=25 type=unweighted\n'+('WHEELS pitch=1 mod=1\n' if wheels else '') if kind=='keyboard-synth' else '')+'STYLE color=black '+style+'\nKNOBS count=2 zone=center\n')
        proc=subprocess.run([str(ENGINE),str(spec),str(p),'7','1'],capture_output=True,text=True,timeout=90)
        if proc.returncode:return proc,None,[]
        model=json.loads((p/'design_1.json').read_text())
        verts=[]
        with (p/'design_1.obj').open() as f:
            for line in f:
                if line.startswith('v '):
                    a,b=line.split('#mr');pos=list(map(float,a.split()[1:4]));m=list(map(float,b.split()));verts.append(pos+m)
        return proc,model,verts

class MaterialsTests(unittest.TestCase):
    def get(self,*a,**kw):
        p,m,v=generate(*a,**kw);self.assertEqual(p.returncode,0,p.stderr);return m,v
    def test_both_wood_panels(self):
        for style,k in [('wood',1),('walnut',1),('oak',2),('maple',3)]:
            for kind,wheels in [('keyboard-synth',True),('keyboard-synth',False),('board',False)]:
                with self.subTest(style=style,kind=kind,wheels=wheels):
                    m,v=self.get('panels='+style,kind,wheels);wood=[a for a in v if a[5]==k]
                    self.assertTrue(wood);left=[a for a in wood if a[0]<5.001];right=[a for a in wood if a[0]>m['width']-5.001]
                    self.assertEqual(len(left),len(right));self.assertEqual(len(left)+len(right),len(wood))
                    self.assertAlmostEqual(min(a[0] for a in left),0,places=2);self.assertAlmostEqual(max(a[0] for a in right),m['width'],places=2)
                    self.assertTrue(all(a[3]==0 for a in wood));self.assertEqual(m['sidePanels'],'walnut' if style=='wood' else style)
                    if wheels:self.assertEqual(sum(p['type']=='wheel' for p in m['parts']),2)
    def test_material_and_finish(self):
        for style,kind,metal,rough in [('material=aluminum finish=brushed',4,.87,.30),('material=steel finish=brushed',4,.94,.30),('material=plastic finish=matte',5,0,.67),('material=aluminum finish=gloss',0,.46,.16)]:
            m,v=self.get(style,'board',False)
            self.assertTrue(any(abs(a[3]-metal)<.001 and abs(a[4]-rough)<.001 and a[5]==kind for a in v))
            self.assertTrue(all(0<=a[3]<=1 and 0<=a[4]<=1 and 0<=a[5]<=5 for a in v))
        m,v=self.get('panels=silver-metal','board',False);self.assertTrue(any(a[5]==4 for a in v));self.assertEqual(m['sidePanels'],'silver-metal')
        p,_,_=generate('material=plastic finish=brushed','board',False);self.assertNotEqual(p.returncode,0)
    def test_keybed_and_layout_preserved(self):
        m,_=self.get('panels=matching');n,_=self.get('panels=walnut material=steel finish=matte')
        self.assertEqual(m['parts'],n['parts']);self.assertEqual(m['keybed'],n['keybed'])

if __name__=='__main__':unittest.main(verbosity=2)
