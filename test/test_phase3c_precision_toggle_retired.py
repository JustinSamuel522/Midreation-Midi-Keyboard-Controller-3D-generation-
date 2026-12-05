"""Phase 3C builder cleanup: legacy precision mode stays grammar-only."""
from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[1]

class PrecisionCheckboxRetirement(unittest.TestCase):
    def test_builder_has_no_unneeded_toggle_or_grammar_reference(self):
        html=(ROOT/'studio/index.html').read_text(encoding='utf8')
        self.assertNotIn('precisionManufacture',html)
        self.assertNotIn('manufactureOption',html)
        self.assertIn('id="chassisStyle"',html)
        self.assertIn('id="brandPosition"',html)
        self.assertIn('${panelOption}${deckOption}${chassisOption}',html)

    def test_existing_advanced_manufacturing_grammar_remains_compatible(self):
        src=(ROOT/'src/main.cpp').read_text(encoding='utf8')
        self.assertIn('s.manufacturing=get(a,"manufacturing",s.manufacturing);',src)
        self.assertIn('void renderPhase3CManufacture(',src)

if __name__=='__main__':
    unittest.main()
