"""Phase 1D mesh-level and integrated generator regression tests."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
ENGINE=ROOT/'build/midi_generator'
HARNESS=r"""
#define main midreation_generator_main
#include "main.cpp"
#undef main
int main(){
  const vector<string> types={"knob","fader","pad","button","clicky","display","xypad","switch","led","footswitch","joystick","ribbon","port"};
  for(const auto& t:types){
    for(auto size:vector<pair<double,double>>{{4,4},{17,59},{27,27},{120,67},{400,300},{4,100},{100,4}}){
      Part p{t,"test","cyan",31,47,size.first,size.second,12};
      Mesh m;
      if(!m.premiumControl(p,58.)||m.faceCount<12){cerr<<"Missing mesh "<<t<<endl;return 1;}
      double high=58.;set<pair<double,double>> materials;
      for(const auto& v:m.vertices){
        if(!isfinite(v.p.x)||!isfinite(v.p.y)||!isfinite(v.p.z)||
            !isfinite(v.n.x)||!isfinite(v.n.y)||!isfinite(v.n.z)||
            v.p.x<p.x-1e-6||v.p.x>p.x+p.w+1e-6||v.p.z<p.z-1e-6||v.p.z>p.z+p.d+1e-6||v.p.y<58.-1e-6){
          cerr<<"Invalid bounds "<<t<<" "<<p.w<<"x"<<p.d<<" vertex "<<v.p.x<<","<<v.p.y<<","<<v.p.z<<endl;return 2;}
        high=max(high,v.p.y);materials.insert({v.metal,v.roughness});
        if(v.metal<0||v.metal>1||v.roughness<0||v.roughness>1)return 3;
      }
      if(high<=58.||materials.size()<2){cerr<<"Missing height or material contrast "<<t<<endl;return 4;}
      if(m.vertices.size()!=size_t(m.faceCount)*3)return 5;
      if(m.currentMetal!=.12||m.currentRoughness!=.36)return 6;
    }
  }
  Mesh m; Part p{"wheel","test","cyan",0,0,35,29,12};
  if(m.premiumControl(p,58.)||!m.vertices.empty())return 7;
  cout<<"Validated 91 component/size combinations; wheel path unchanged."<<endl;
}
"""

class PremiumControls(unittest.TestCase):
    def test_mesh_bounds_and_materials(self):
        with tempfile.TemporaryDirectory() as td:
            work=Path(td);src=work/'check.cpp';exe=work/'check'
            src.write_text(HARNESS)
            subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-O1','-I',str(ROOT/'src'),str(src),'-o',str(exe)],check=True,timeout=120)
            subprocess.run([str(exe)],check=True,timeout=30)

    def test_integration(self):
        brief='CONTROLLERTYPE controller=board\nKNOBS count=4 zone=top-left\nFADERS count=4 zone=top-left\nPADS count=4 zone=right\nBUTTONS regular=3 clicky=3 zone=bottom\nDISPLAY size=small zone=center\nSWITCHES count=2 zone=top-right\nLEDS count=2\nJOYSTICK count=1\nXYPAD count=1\nRIBBON count=1\nPORTS count=2\nFOOTSWITCHES count=1\n'
        with tempfile.TemporaryDirectory() as td:
            work=Path(td);spec=work/'input.board';spec.write_text(brief)
            p=subprocess.run([str(ENGINE),str(spec),str(work),'7','1'],capture_output=True,text=True,timeout=90)
            self.assertEqual(p.returncode,0,p.stderr)
            m=json.loads((work/'design_1.json').read_text())
            expected={'knob':4,'fader':4,'pad':4,'button':3,'clicky':3,'display':1,'switch':2,'led':2,'joystick':1,'xypad':1,'ribbon':1,'port':2,'footswitch':1}
            for t,n in expected.items():self.assertEqual(sum(p['type']==t for p in m['parts']),n,t)
            self.assertGreater(m['triangles'],6000)
            obj=work/'design_1.obj';self.assertLess(obj.stat().st_size,50_000_000)
            with obj.open() as f:
                self.assertTrue(f.readline().startswith('# Midreation C++ procedural OBJ'))
                self.assertTrue(any('#mr ' in line for line in f))

if __name__=='__main__':unittest.main(verbosity=2)
