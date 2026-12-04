"""Manufacturing-detail integration and actual OBJ aperture tests."""
import json, os, subprocess, tempfile, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
ENGINE=Path(os.environ.get('MIDREATION_ENGINE',ROOT/'build/midi_generator'))

def generate(kind, io, panels='matching'):
    with tempfile.TemporaryDirectory() as t:
        p=Path(t); spec=p/'input.board'
        keyboard='KEYBED keys=25 type=unweighted\nWHEELS pitch=1 mod=1\n' if kind=='keyboard-synth' else ''
        spec.write_text(f'CONTROLLERTYPE controller={kind}\n'+keyboard+f'STYLE color=black panels={panels} rear_io={io}\nKNOBS count=2 zone=center\n')
        proc=subprocess.run([str(ENGINE),str(spec),str(p),'7','1'],capture_output=True,text=True,timeout=90)
        if proc.returncode:return proc,None,[]
        model=json.loads((p/'design_1.json').read_text()); verts=[]
        with (p/'design_1.obj').open() as f:
            for line in f:
                if line.startswith('v '):verts.append(tuple(map(float,line.split()[1:4])))
        return proc,model,verts

def rear_hit(v,x,y):
    depths=[]
    for i in range(0,len(v),3):
        a,b,c=v[i:i+3]
        if x<min(a[0],b[0],c[0])-1e-6 or x>max(a[0],b[0],c[0])+1e-6:continue
        if y<min(a[1],b[1],c[1])-1e-6 or y>max(a[1],b[1],c[1])+1e-6:continue
        ux,uy=b[0]-a[0],b[1]-a[1];vx,vy=c[0]-a[0],c[1]-a[1]
        det=ux*vy-uy*vx
        if abs(det)<1e-10:continue
        s=((x-a[0])*vy-(y-a[1])*vx)/det;t=(ux*(y-a[1])-uy*(x-a[0]))/det
        if s>=-1e-6 and t>=-1e-6 and s+t<=1+1e-6:depths.append(a[2]+s*(b[2]-a[2])+t*(c[2]-a[2]))
    return min(depths) if depths else None

class ManufacturingTests(unittest.TestCase):
    def get(self,*args):
        p,m,v=generate(*args);self.assertEqual(p.returncode,0,p.stderr);return m,v

    def test_keyboard_bank_is_raised_and_centered(self):
        model,v=self.get('keyboard-synth','standard');c=model['width']/2
        cy=model['keybed']['controlDeckHeight']/2
        self.assertAlmostEqual(cy,29.0)
        pitch=min(27.,(min(154.,model['width']-2*max(5.,model['cgi']['cornerRadius'])-4.)-46.)/4.)
        # Probe USB tongue, both MIDI centers and sustain center, plus the
        # empty space between the DC pin and the surrounding annular contact.
        for x,y in ((c-2*pitch,cy),(c-pitch,cy),(c,cy),(c+pitch,cy),(c+2*pitch+1.6,cy)):
            hit=rear_hit(v,x,y);self.assertIsNotNone(hit);self.assertGreaterEqual(hit,1.5,(x,y,hit))
        # The DC pin is intentionally nearer than the empty socket cavity.
        self.assertAlmostEqual(rear_hit(v,c+2*pitch,cy),1.05,places=2)
        self.assertAlmostEqual(rear_hit(v,c+pitch/2,cy),.35,places=2)
        # Solid wall at the previous low port height and above the new bank.
        for y in (9.15,cy+10.):
            self.assertAlmostEqual(rear_hit(v,c,y),.35,places=2)

    def test_desktop_uses_single_usb_c_only(self):
        model,v=self.get('board','standard');c=model['width']/2;cy=15.
        self.assertGreaterEqual(rear_hit(v,c,cy),1.5)
        self.assertAlmostEqual(rear_hit(v,c-18.,cy),.35,places=2)
        self.assertAlmostEqual(rear_hit(v,c+18.,cy),.35,places=2)
        for dx in (-67.5,-40.5,-13.5,13.5,40.5,67.5):
            self.assertAlmostEqual(rear_hit(v,c+dx,cy),.35,places=2)
        self.assertEqual(model['rearIO'],'standard')

    def test_foot_controller_retains_five_ports(self):
        model,v=self.get('foot','standard');c=model['width']/2;cy=9.15
        pitch=min(27.,(min(154.,model['width']-2*max(5.,model['cgi']['cornerRadius'])-4.)-46.)/4.)
        for dx in (-2*pitch,-pitch,0.,pitch,2*pitch+1.6):
            self.assertGreaterEqual(rear_hit(v,c+dx,cy),1.5)
        self.assertAlmostEqual(rear_hit(v,c+2*pitch,cy),1.05,places=2)

    def test_optional_preserves_layout_and_materials(self):
        for kind in ('board','keyboard-synth'):
            a,va=self.get(kind,'standard','walnut');b,vb=self.get(kind,'none','walnut')
            self.assertEqual(a['parts'],b['parts']);self.assertEqual(a['sidePanels'],b['sidePanels']);self.assertEqual(b['rearIO'],'none')
            self.assertGreater(a['triangles'],b['triangles'])
            self.assertAlmostEqual(rear_hit(vb,b['width']/2,9.15),0.,places=2)
            self.assertTrue(all(-.001<=q[0]<=a['width']+.001 and -.001<=q[2]<=a['depth']+.001 for q in va))

    def test_invalid_option(self):
        p,_,_=generate('board','invalid');self.assertNotEqual(p.returncode,0);self.assertIn('rear_io',p.stderr)

if __name__=='__main__':unittest.main(verbosity=2)
