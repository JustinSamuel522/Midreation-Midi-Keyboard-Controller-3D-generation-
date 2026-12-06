#!/usr/bin/env python3
"""Edit #4 extension regression tests. Run manually after rebuilding."""
import unittest
from test_phase3_edit4_components import generate, part


class Edit4Extension(unittest.TestCase):
    def test_display_sizes(self):
        for size,w,d in [('small',62,37),('medium',94,49),('large',120,67)]:
            with self.subTest(size=size):
                model,svg,_=generate(f'DISPLAY count=1 size={size}')
                p=part(model,'display')
                self.assertEqual((p['w'],p['d'],p['h']),(w,d,3))
                glass=next(e for e in svg.iter() if e.get('fill')=='#123c50')
                self.assertAlmostEqual(float(glass.get('width')),w-.15*d,places=2)
                self.assertAlmostEqual(float(glass.get('height')),.85*d,places=2)
        model,_,_=generate('DISPLAY count=1')
        self.assertEqual((part(model,'display')['w'],part(model,'display')['d']),(94,49))

    def test_regular_and_latch_colors_independent(self):
        for color,hexcolor in [('cyan','#4fd6d4'),('black','#11131b')]:
            model,svg,_=generate(f'BUTTONS regular=2 clicky=1 regular_color={color} latch_color=red')
            p=part(model,'button')
            self.assertEqual((p['w'],p['d'],p['h'],p['color']),(21,16,4,hexcolor))
            self.assertEqual(part(model,'clicky')['color'],'#c91b26')
            self.assertIn(hexcolor,{e.get('fill') for e in svg.iter()})
        model,_,_=generate('BUTTONS count=1 regular_color=black')
        self.assertEqual(part(model,'button')['color'],'#11131b')
        model,_,_=generate('BUTTONS regular=1')
        self.assertEqual(part(model,'button')['color'],'#4fd6d4')

    def test_invalid_choices(self):
        for line in ['DISPLAY count=1 size=huge','BUTTONS regular=1 regular_color=green','BUTTONS count=1 regular_color=green']:
            self.assertIn('Error:',generate(line,False))


if __name__=='__main__':
    unittest.main(verbosity=2)
