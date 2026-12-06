#!/usr/bin/env python3
"""Edit #4: actual generator output, dimensions, finishes and validation."""
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
EXE = ROOT / 'build' / 'midi_generator'


def generate(lines, expect_ok=True, controller='board'):
    with tempfile.TemporaryDirectory() as tmp:
        p = Path(tmp)
        spec = p / 'input.board'
        spec.write_text('CONTROLLERTYPE controller='+controller+'\n'+lines+'\n', encoding='utf-8')
        result = subprocess.run([str(EXE), str(spec), str(p), '7', '1'], capture_output=True, text=True, timeout=90)
        if not expect_ok:
            if result.returncode == 0:
                raise AssertionError('Invalid grammar accepted: '+lines)
            return result.stderr
        if result.returncode:
            raise AssertionError(result.stderr)
        model = json.loads((p/'design_1.json').read_text())
        svg = ET.parse(p/'design_1.svg').getroot()
        obj = (p/'design_1.obj').read_bytes()
        if not obj or model['triangles'] <= 0:
            raise AssertionError('Empty model')
        return model, svg, obj


def part(model, kind):
    return next(p for p in model['parts'] if p['type']==kind)


class Edit4(unittest.TestCase):
    def test_sizes_and_paired_channel_bank(self):
        for knob, travel, height in [(12,30,8),(18,45,12),(25,60,15)]:
            with self.subTest(knob=knob, travel=travel):
                model, svg, _ = generate(f'KNOBS count=4 zone=center layout=row diameter={knob}\nFADERS count=4 zone=center layout=row travel={travel}')
                ks=[p for p in model['parts'] if p['type']=='knob']
                fs=[p for p in model['parts'] if p['type']=='fader']
                self.assertEqual(len(ks),4); self.assertEqual(len(fs),4)
                for k,f in zip(ks,fs):
                    self.assertEqual((k['w'],k['d'],k['h'],k['diameterMm']),(knob,knob,height,knob))
                    self.assertEqual((f['w'],f['d'],f['h'],f['travelMm']),(17,travel+16,5,travel))
                    self.assertAlmostEqual(k['x']+k['w']/2,f['x']+f['w']/2,places=2)
                    self.assertLess(k['z']+k['d'],f['z'])
                rects=[e.attrib for e in svg.iter() if e.tag.endswith('rect')]
                slots=[e for e in rects if e.get('fill')=='#202838']
                self.assertEqual(len(slots),4)
                for slot in slots:
                    self.assertGreater(float(slot['height']), travel)
                    self.assertLess(float(slot['height']), travel+16)

    def test_defaults_and_colors(self):
        model, svg, obj = generate('KNOBS count=1\nFADERS count=1\nPADS count=2\nBUTTONS regular=1 clicky=1')
        self.assertEqual(part(model,'knob')['diameterMm'],12)
        self.assertEqual(part(model,'fader')['travelMm'],45)
        pad=part(model,'pad'); button=part(model,'button'); latch=part(model,'clicky')
        self.assertEqual((pad['w'],pad['d'],pad['h']),(27,27,5))
        self.assertEqual((button['w'],button['d'],button['h'],button['color']),(21,16,4,'#4fd6d4'))
        self.assertEqual((latch['w'],latch['d'],latch['h']),(20,18,11))
        self.assertEqual(pad['color'],'#f0ede3'); self.assertEqual(pad['borderColor'],'#0b0c0d')
        self.assertEqual(latch['color'],'#7a7d82')
        model2, svg2, obj2=generate('KNOBS count=1\nFADERS count=1\nPADS count=2 finish=black-blue\nBUTTONS regular=1 clicky=1 latch_color=red')
        self.assertEqual(part(model2,'pad')['color'],'#131417')
        self.assertEqual(part(model2,'pad')['borderColor'],'#1a6bf2')
        self.assertEqual(part(model2,'clicky')['color'],'#c91b26')
        for m,s in ((model,svg),(model2,svg2)):
            fills={e.get('fill') for e in s.iter()}
            self.assertIn(part(m,'pad')['color'],fills)
            self.assertIn(part(m,'pad')['borderColor'],fills)
            self.assertIn(part(m,'clicky')['color'],fills)
        self.assertNotEqual(obj,obj2)

    def test_legacy_and_keyboard(self):
        model,_,_=generate('KEYBED keys=25 type=unweighted\nENCODERS count=1 width=19 depth=19\nSLIDERS count=1 width=17 depth=59\nDRUMPADS count=1 color=purple\nBUTTONS mechanical=1',controller='keyboard-synth')
        self.assertEqual(part(model,'knob')['w'],19)
        self.assertEqual(part(model,'fader')['d'],59)
        self.assertEqual(part(model,'pad')['color'],'#a17afa')
        self.assertEqual(part(model,'clicky')['h'],11)

    def test_invalid_options(self):
        for line in ['KNOBS count=1 diameter=13','KNOBS count=1 diameter=12 width=19','FADERS count=1 travel=100','FADERS count=1 travel=30 depth=59','PADS count=1 finish=other','PADS count=1 finish=black-blue color=red','BUTTONS clicky=1 latch_color=green']:
            with self.subTest(line=line):
                self.assertIn('Error:',generate(line,False))


if __name__=='__main__':
    unittest.main()
