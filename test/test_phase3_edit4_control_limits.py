#!/usr/bin/env python3
"""Manual regression suite. Build the generator before running this file."""
import subprocess
import tempfile
from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[1]
ENGINE=ROOT/'build'/'midi_generator'


def run_spec(lines,keys=0,kind=None):
    with tempfile.TemporaryDirectory() as tmp:
        folder=Path(tmp)
        spec=folder/'input.board'
        head='CONTROLLERTYPE controller='+ (kind or ('keyboard-synth' if keys else 'board'))+'\n'
        if keys: head+=f'KEYBED keys={keys} type=semi-weighted\n'
        # Small fixed chassis makes these parser checks inexpensive. An otherwise
        # valid large design may fail physical placement; that is not a cap failure.
        spec.write_text(head+'BODY width=180 depth=130\n'+lines+'\n',encoding='utf8')
        return subprocess.run([str(ENGINE),str(spec),str(folder),'7','1'],capture_output=True,text=True,timeout=30)


class ControlLimits(unittest.TestCase):
    def setUp(self):
        self.assertTrue(ENGINE.is_file(),'Build first: cmake --build build')

    def test_family_limits_cannot_be_split_across_commands(self):
        for text,name,cap in [
            ('KNOBS count=28\nENCODERS count=29','Knobs / encoders',56),
            ('FADERS count=24\nSLIDERS count=25','Faders',48),
            ('BUTTONS count=28\nBUTTONS regular=29','Regular buttons',56),
            ('BUTTONS clicky=28\nBUTTONS mechanical=29','Latch buttons',56),
            ('PADS grid=8x8\nDRUMPADS count=1','Drum pads',64)]:
            with self.subTest(name=name):
                p=run_spec(text)
                self.assertNotEqual(p.returncode,0)
                self.assertIn(f'{name} limit is {cap}',p.stderr)

    def test_exact_family_boundary_is_not_a_budget_error(self):
        for text in ('KNOBS count=56','FADERS count=48','BUTTONS regular=56',
                     'BUTTONS clicky=56','PADS grid=8x8'):
            with self.subTest(text=text):
                p=run_spec(text)
                self.assertNotIn('limit is',p.stderr)

    def test_keyboard_and_desktop_caps(self):
        # LED commands are used here to isolate the aggregate parser guard;
        # the advanced grammar has historically permitted larger LED groups.
        for keys,cap in [(0,200),(25,64),(37,80),(49,100),(61,128),(73,150),(76,160),(88,200)]:
            with self.subTest(keys=keys):
                p=run_spec(f'LEDS count={cap+1}',keys)
                self.assertNotEqual(p.returncode,0)
                self.assertIn(f'is {cap} (requested {cap+1})',p.stderr)
                p=run_spec(f'LEDS count={cap}',keys)
                self.assertNotIn('Total control limit',p.stderr)

    def test_wheels_and_explicit_connections_count(self):
        p=run_spec('LEDS count=63\nWHEELS pitch=1 mod=1',25)
        self.assertIn('is 64 (requested 65)',p.stderr)
        p=run_spec('LEDS count=64\nPORTS count=1',25)
        self.assertIn('is 64 (requested 65)',p.stderr)
        p=run_spec('LEDS count=62\nWHEELS pitch=1 mod=1',25)
        self.assertNotIn('Total control limit',p.stderr)

    def test_inferred_keybed_and_custom_key_count(self):
        p=run_spec('LEDS count=101',kind='keyboard-synth')
        self.assertIn('49-key keyboard is 100',p.stderr)
        p=run_spec('LEDS count=81',30)
        self.assertIn('30-key keyboard is 80',p.stderr)

    def test_mixed_total(self):
        p=run_spec('KNOBS count=56\nFADERS count=48\nBUTTONS regular=56\nPADS count=41')
        self.assertIn('is 200 (requested 201)',p.stderr)


if __name__=='__main__':
    unittest.main(verbosity=2)
