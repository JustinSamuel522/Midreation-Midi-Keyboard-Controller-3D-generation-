"""Phase 2D: verify actual printed ink meshes and optional branding."""
import json, os, subprocess, tempfile, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
ENGINE=Path(os.environ.get('MIDREATION_ENGINE',ROOT/'build/midi_generator'))
def generate(kind='board',style='',extra='',knobs=True):
    with tempfile.TemporaryDirectory() as td:
        p=Path(td);spec=p/'input.board'
        keys='KEYBED keys=25 type=unweighted\nWHEELS pitch=1 mod=1\n' if kind=='keyboard-synth' else ''
        spec.write_text(f'CONTROLLERTYPE controller={kind}\n'+keys+f'STYLE color=black {style}\n'+('KNOBS count=3 zone=center\n' if knobs else '')+extra)
        proc=subprocess.run([str(ENGINE),str(spec),str(p),'7','1'],capture_output=True,text=True,timeout=90)
        if proc.returncode:return proc,None,[]
        model=json.loads((p/'design_1.json').read_text());ink=[]
        with (p/'design_1.obj').open() as f:
            for line in f:
                if not line.startswith('v '):continue
                a,b=line.split('#mr');m=list(map(float,b.split()))
                if abs(m[0])<1e-6 and abs(m[1]-.84)<1e-6 and abs(m[2])<1e-6:
                    ink.append(tuple(map(float,a.split()[1:4])))
        return proc,model,ink
class PrintedLabels(unittest.TestCase):
    def get(self,*args):
        proc,m,v=generate(*args);self.assertEqual(proc.returncode,0,proc.stderr);return m,v
    def test_toggle_and_layout(self):
        for kind,deck in [('board',30.),('keyboard-synth',58.)]:
            m,v=self.get(kind,'labels=on brand=MIDREATION');n,u=self.get(kind,'labels=off brand=MIDREATION')
            self.assertEqual(m['parts'],n['parts']);self.assertTrue(m['printedLabels']);self.assertFalse(n['printedLabels']);self.assertGreater(m['triangles'],n['triangles']);self.assertGreater(len(v),len(u))
            top=[q for q in v if abs(q[1]-deck-.035)<.001];rear=[q for q in v if abs(q[2]-.315)<.001]
            self.assertTrue(top);self.assertTrue(rear)
            for x,y,z in top:
                self.assertTrue(0<=x<=m['width'] and 0<=z<=m['depth'])
                for p in m['parts']:
                    if p['type']!='body':self.assertFalse(p['x']<x<p['x']+p['w'] and p['z']<z<p['z']+p['d'],(x,z,p))
    def test_custom_brand_and_no_rear(self):
        m,v=self.get('board','brand=STUDIO_61 rear_io=none');self.assertEqual(m['brand'],'STUDIO 61');self.assertFalse(any(abs(q[2]-.315)<.001 for q in v))
        n,u=self.get('board','brand=NONE rear_io=none');self.assertEqual(n['brand'],'NONE');self.assertGreater(len(v),len(u))
    def test_pad_labels_on_playing_surfaces(self):
        for kind,deck in [('board',30.),('keyboard-synth',58.)]:
            m,v=self.get(kind,'brand=NONE rear_io=none','PADS grid=4x3 zone=center spacing=0\n')
            pads=[p for p in m['parts'] if p['type']=='pad'];self.assertEqual(len(pads),12)
            for p in pads:
                s=min(min(p['w'],p['d'])/20.,1.8)
                y=deck+.85*s+max(2.5*s,p['h'])+.035
                ink=[q for q in v if abs(q[1]-y)<.002 and p['x']<q[0]<p['x']+p['w'] and p['z']<q[2]<p['z']+p['d']]
                self.assertTrue(ink,p)
                self.assertTrue(all(abs(q[0]-p['x']-p['w']/2)<=p['w']*.275+.002 and abs(q[2]-p['z']-p['d']/2)<=min(p['w'],p['d'])*.10+.002 for q in ink))
    def test_brand_regions(self):
        from collections import Counter
        extra='BODY width=600 depth=340\nKNOBS count=1 zone=center\n'
        baseline,u=self.get('board','brand=NONE rear_io=none',extra,False)
        for position in ('front-left','front-center','front-right','rear-left','rear-center','rear-right'):
            with self.subTest(position=position):
                m,v=self.get('board',f'brand=LOGO rear_io=none brand_position={position}',extra,False)
                self.assertEqual(m['parts'],baseline['parts'])
                v=list((Counter(v)-Counter(u)).elements())
                self.assertEqual(m['brandPosition'],position)
                self.assertTrue(v)
                # Subtract the identical control-only ink to isolate logo vertices.
                margin=max(16.,m['cgi']['cornerRadius']+5.)
                third=(m['width']-2*margin)/3.
                col={'left':0,'center':1,'right':2}[position.split('-')[1]]
                low=margin+third*col;high=low+third
                mid=(17.+m['depth']-12.)/2.
                self.assertTrue(all(low-.002<=x<=high+.002 for x,y,z in v))
                self.assertTrue(all(z>=mid-.002 if position.startswith('front') else z<=mid+.002 for x,y,z in v))
    def test_invalid_settings(self):
        for s in ('labels=bad','brand=INVALID!','brand_position=invalid'):
            p,_,_=generate('board',s);self.assertNotEqual(p.returncode,0)
if __name__=='__main__':unittest.main(verbosity=2)
