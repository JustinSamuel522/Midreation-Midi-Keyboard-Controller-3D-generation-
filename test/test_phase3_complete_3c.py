"""Phase 3C: machining accents are opt-in, low, and do not move controls."""
from pathlib import Path
import os,subprocess,json,tempfile,unittest
ROOT=Path(__file__).resolve().parents[1]
ENGINE=Path(os.environ.get('MIDREATION_ENGINE',ROOT/'build/midi_generator'))
BASE='CONTROLLERTYPE controller=keyboard-synth\nKEYBED keys=49 type=unweighted\nKNOBS count=5 zone=center\nFADERS count=5 zone=center\n'
def run(t,finish):
    p=Path(t);p.mkdir(parents=True,exist_ok=True)
    (p/'in.board').write_text(BASE+f'STYLE chassis_style=modern-workstation manufacturing={finish}\n')
    r=subprocess.run([str(ENGINE),str(p/'in.board'),str(p),'7','1'],capture_output=True,text=True,timeout=90)
    if r.returncode:raise AssertionError(r.stderr)
    return json.loads((p/'design_1.json').read_text()),[v for v in (p/'design_1.obj').read_text().splitlines() if v.startswith('v ')]
class PrecisionManufactureTests(unittest.TestCase):
    def test_opt_in_without_component_change(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            old,v1=run(root/'standard','standard')
            new,v2=run(root/'precision','precision')
            self.assertEqual(old['parts'],new['parts'])
            self.assertEqual(old['depth'],new['depth'])
            self.assertEqual(new['manufacturing'],'precision')
            self.assertGreater(len(v2),len(v1))
            i=0
            for v in v2:
                if i<len(v1) and v==v1[i]:i+=1
            self.assertEqual(i,len(v1))
    def test_precision_option_is_legacy_grammar_only(self):
        self.assertNotIn('id="precisionManufacture"',(ROOT/'studio/index.html').read_text())
if __name__=='__main__':unittest.main()
