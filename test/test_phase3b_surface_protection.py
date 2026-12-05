"""Revised Phase 3B regression: style meshes must protect component placements."""
import json, os, subprocess, tempfile, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
ENGINE=Path(os.environ.get('MIDREATION_ENGINE',ROOT/'build/midi_generator'))
STYLE='elevated-controller'

def run(folder,style,additional=''):
    folder.mkdir(parents=True,exist_ok=True)
    spec=('CONTROLLERTYPE controller=keyboard-synth\n'
          'KEYBED keys=25 type=unweighted\n'
          'KNOBS count=3 zone=center\n'
          'WHEELS pitch=1 mod=1\n'
          f'STYLE chassis_style={style} synth_panel=flat brand=MIDREATION '
          f'brand_position=front-center panels=walnut {additional}\n')
    board=folder/'input.board';board.write_text(spec)
    proc=subprocess.run([str(ENGINE),str(board),str(folder),'7','1'],
          capture_output=True,text=True,timeout=85)
    if proc.returncode:raise AssertionError(f'{style} exit {proc.returncode}: {proc.stderr}')
    return (json.loads((folder/'design_1.json').read_text()),
            (folder/'design_1.obj').read_bytes())

class StyleRegression(unittest.TestCase):
    def test_style_geometry_and_unchanged_parts(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            classic,original=run(root/'classic','classic')
            changed,obj=run(root/'style',STYLE)
            self.assertEqual(classic['parts'],changed['parts'],
                 'Style must not relocate the keybed, controls or wheels')
            self.assertEqual((classic['width'],classic['depth']),
                             (changed['width'],changed['depth']))
            self.assertEqual(changed['chassisStyle'],STYLE)
            self.assertNotEqual(original,obj,'Style must produce real geometry')
            # The same logo placement choice is honored for all styles.
            self.assertEqual(classic['brandPosition'],changed['brandPosition'])

if __name__=='__main__':unittest.main()
