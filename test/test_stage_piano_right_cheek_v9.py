"""Stage V9: right end cheek no longer protrudes above the curved front nose."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]

class StageRightCheekTests(unittest.TestCase):
    def test_only_stage_gets_tapered_tip(self):
        src = (ROOT / 'src' / 'main.cpp').read_text()
        self.assertIn('MIDREATION_STAGE_PIANO_RIGHT_CHEEK_V9', src)
        self.assertIn('void stagePianoTaperKeybedCheek(', src)
        self.assertIn('if(l.spec.chassisStyle=="stage-piano")\n        stagePianoTaperKeybedCheek(', src)
        self.assertIn('else\n        roundedPrism(keyRight+3.3,lowShellTop-1.0', src)
        self.assertIn('const double tipHeight=min(2.5,max(1.0,h*.12));', src)
        self.assertIn('cos(PI*t)', src)

    def test_previous_stage_front_roll_still_present(self):
        src = (ROOT / 'src' / 'main.cpp').read_text()
        self.assertIn('MIDREATION_STAGE_PIANO_VERTICAL_FRONT_V8', src)
        self.assertIn('void stagePianoTopFrontRoll(', src)
        self.assertIn('const double jointEnd=min(z+d-4.8,keyFront+6.5);', src)

if __name__=='__main__': unittest.main(verbosity=2)
