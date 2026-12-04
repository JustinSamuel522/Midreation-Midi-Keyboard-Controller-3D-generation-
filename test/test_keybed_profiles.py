"""Universal-keybed regressions: actual mesh vertices, dimensions, and layout."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
ENGINE=Path(os.environ.get('MIDREATION_ENGINE',str(ROOT/'build'/'midi_generator')))

def generate(action='unweighted',keys=25,extra='',options='',mesh=False,wheels=True):
    with tempfile.TemporaryDirectory() as td:
        root=Path(td); inp=root/'input.board'
        inp.write_text(f'CONTROLLERTYPE controller=keyboard-synth\nKEYBED keys={keys} type={action} {options}\n'+('WHEELS pitch=1 mod=1\n' if wheels else '')+extra,encoding='utf8')
        p=subprocess.run([str(ENGINE),str(inp),str(root),'7','1'],capture_output=True,text=True,timeout=90)
        if p.returncode:return p,None,[]
        m=json.loads((root/'design_1.json').read_text())
        v=[]
        if mesh:
            with (root/'design_1.obj').open() as f:
                for line in f:
                    if line.startswith('v '):v.append(tuple(map(float,line.split()[1:7])))
        return p,m,v

def parts(m,t):return [p for p in m['parts'] if p['type']==t]

class UniversalKeybed(unittest.TestCase):
    def model(self,*args,**kw):
        p,m,v=generate(*args,**kw);self.assertEqual(p.returncode,0,p.stderr);return m,v

    def test_shared_dimensions_and_mesh(self):
        for action in ('unweighted','semi-weighted','weighted','hammer'):
            with self.subTest(action=action):
                m,v=self.model(action,mesh=True);k=m['keybed'];white=parts(m,'white_key');black=parts(m,'black_key')
                self.assertEqual(len(white)+len(black),25)
                self.assertEqual((k['whiteWidth'],k['whiteHeight'],k['exposedWhiteKeyLength']),(22,21,150))
                self.assertEqual((k['blackWidth'],k['exposedBlackKeyLength'],k['blackRise']),(11.5,88,11.5))
                for p in white:
                    self.assertAlmostEqual(p['w'],22);self.assertAlmostEqual(p['h'],21)
                    self.assertAlmostEqual(p['d']-m['cgi']['keybedOverhang'],150)
                    self.assertAlmostEqual(p['z']+p['d'],m['depth']-12)
                for a,b in zip(white,white[1:]):self.assertAlmostEqual(b['x']-a['x']-a['w'],.65,places=2)
                for p in black:
                    self.assertAlmostEqual(p['w'],11.5);self.assertAlmostEqual(p['d']-m['cgi']['keybedOverhang'],88)
                    self.assertAlmostEqual(p['h'],32.5)
                # Inspect rendered geometry, not just JSON. Zero tilt, default ivory.
                p=white[2];q=black[1];tray=k['trayHeight'];front=p['z']+p['d']
                ivory=[a for a in v if p['x']-.01<=a[0]<=p['x']+p['w']+.01 and front-20.01<=a[2]<=front+.01 and min(a[3:6])>.60]
                self.assertTrue(ivory)
                self.assertAlmostEqual(max(a[1] for a in ivory),tray+21,places=2)
                if action=='unweighted':
                    self.assertFalse(any(a[1]<tray+12.10 and a[2]>front-19.9 for a in ivory))
                # Exclude rear cover and white surface; the black key has its own plateau.
                dark=[a for a in v if q['x']-.01<=a[0]<=q['x']+q['w']+.01 and q['z']+m['cgi']['keybedOverhang']+2<=a[2]<=q['z']+q['d']+.01 and max(a[3:6])<.40]
                self.assertTrue(dark)
                self.assertAlmostEqual(max(a[1] for a in dark),tray+32.5,places=2)
                self.assertGreater(k['controlDeckHeight']-4.2,tray+32.5)
                self.assertEqual(len(parts(m,'wheel')),2)

    def test_counts_controls_and_enclosure(self):
        for n in (37,61,88):
            m,_=self.model('weighted',keys=n,extra='KNOBS count=4 zone=center\nFADERS count=4 zone=center\n')
            self.assertEqual(len(parts(m,'white_key'))+len(parts(m,'black_key')),n)
            if n==88:self.assertEqual((len(parts(m,'white_key')),len(parts(m,'black_key'))),(52,36))
            key_back=min(p['z'] for p in parts(m,'white_key'))
            for p in parts(m,'knob')+parts(m,'fader'):self.assertLess(p['z']+p['d'],key_back)
            for p in m['parts']:
                self.assertGreaterEqual(p['x'],0);self.assertGreaterEqual(p['z'],0)
                self.assertLessEqual(p['x']+p['w'],m['width']+.001);self.assertLessEqual(p['z']+p['d'],m['depth']+.001)

    def test_fixed_and_custom_dimensions(self):
        m,_=self.model('weighted',keys=88,extra='BODY width=1450 depth=400\n',options='exposed_length=175')
        self.assertEqual((m['width'],m['depth']),(1450,400));self.assertEqual(m['keybed']['exposedWhiteKeyLength'],175)
        self.assertEqual(parts(m,'white_key')[0]['w'],22)
        p,_,_=generate('weighted',88,extra='BODY width=600 depth=400\n');self.assertNotEqual(p.returncode,0);self.assertIn('keybed',p.stderr.lower())
        p,_,_=generate('weighted',25,extra='BODY depth=180\n');self.assertNotEqual(p.returncode,0);self.assertIn('keybed',p.stderr.lower())
        p,_,_=generate('weighted',25,options='exposed_length=250');self.assertNotEqual(p.returncode,0);self.assertIn('exposed_length',p.stderr)

    def test_profiles_and_alias(self):
        u,_=self.model('unweighted');s,_=self.model('semi-weighted');w,_=self.model('weighted');h,_=self.model('hammer')
        self.assertLess(u['depth'],s['depth']);self.assertLess(s['depth'],w['depth']);self.assertEqual(w['keybed'],h['keybed']);self.assertEqual(w['parts'],h['parts'])
        self.assertEqual([u['keycapProfile'],s['keycapProfile'],w['keycapProfile']],['waterfall','semi-weighted','weighted'])

if __name__=='__main__':unittest.main(verbosity=2)
