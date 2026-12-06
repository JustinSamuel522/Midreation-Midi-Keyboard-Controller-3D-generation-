#!/usr/bin/env python3
"""Manual regression suite: build separately, then run this file."""
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
import itertools

ROOT=Path(__file__).resolve().parents[1]
ENGINE=ROOT/'build'/'midi_generator'
PLACEMENTS=('top-left-flush','left-strip-horizontal','bottom-left-flush','left-strip-vertical')
STYLES=('standard','thin','metallic')

def generate(spec):
    with tempfile.TemporaryDirectory() as folder:
        path=Path(folder);request=path/'spec.board';request.write_text(spec)
        result=subprocess.run([str(ENGINE),str(request),str(path),'7','1'],capture_output=True,text=True,timeout=90)
        if result.returncode: raise AssertionError(result.stderr)
        model=json.loads((path/'design_1.json').read_text())
        assert (path/'design_1.obj').stat().st_size>0
        assert (path/'design_1.svg').stat().st_size>0
        return model

def parts(m,t): return [p for p in m['parts'] if p['type']==t]

def keyboard(placement,style,keys=61,extra='',pitch=1,mod=1):
    return generate(f'CONTROLLERTYPE controller=keyboard-synth\nKEYBED keys={keys} type=semi-weighted\nWHEELS pitch={pitch} mod={mod} placement={placement} style={style}\n'+extra)

class WheelTests(unittest.TestCase):
    def test_all_combinations(self):
        for placement,style in itertools.product(PLACEMENTS,STYLES):
            with self.subTest(placement=placement,style=style):
                m=keyboard(placement,style);w=parts(m,'wheel');keys=parts(m,'white_key')
                self.assertEqual(len(w),2);self.assertEqual(m['wheelPlacement'],placement)
                self.assertEqual(m['wheelStyle'],style)
                for p in w:
                    self.assertEqual((p['w'],p['d'],p['diameterMm'],p['gripWidthMm']),(24,34,24,5 if style=='thin' else 10))
                self.assertEqual([p['wheelRole'] for p in w],['pitch','mod'])
                if placement.endswith('vertical'):
                    self.assertAlmostEqual(w[0]['x'],w[1]['x']);self.assertAlmostEqual(w[1]['z']-w[0]['z']-34,4)
                else:
                    self.assertAlmostEqual(w[0]['z'],w[1]['z']);self.assertAlmostEqual(w[1]['x']-w[0]['x']-24,4)
                if placement.endswith('flush'):
                    self.assertLessEqual(w[0]['z']+34,min(k['z'] for k in keys));self.assertLess(min(k['x'] for k in keys),20)
                else:
                    self.assertLess(w[1]['x']+24,min(k['x'] for k in keys))
    def test_styles_and_collision(self):
        for style in ('classic','modern-workstation','vintage-synth','stage-piano','elevated-controller'):
            with self.subTest(chassis=style):
                m=keyboard('bottom-left-flush','metallic',extra=f'STYLE chassis_style={style}\nKNOBS count=8 zone=bottom-left\nFADERS count=8 zone=bottom-left\n')
                for a in parts(m,'wheel'):
                    for b in parts(m,'knob')+parts(m,'fader'):
                        self.assertFalse(a['x']<b['x']+b['w'] and a['x']+a['w']>b['x'] and a['z']<b['z']+b['d'] and a['z']+a['d']>b['z'])
        keyboard('top-left-flush','thin',extra='STYLE synth_panel=hinged panel_angle=30\n')
    def test_single_and_none(self):
        for pitch,mod in ((1,0),(0,1),(0,0)):
            m=keyboard('left-strip-horizontal','standard',pitch=pitch,mod=mod)
            self.assertEqual(len(parts(m,'wheel')),pitch+mod)
            if pitch+mod:self.assertEqual(parts(m,'wheel')[0]['wheelRole'],'pitch' if pitch else 'mod')
    def test_desktop_and_legacy(self):
        m=generate('CONTROLLERTYPE controller=board\nWHEELS pitch=1 mod=1 placement=top-left-flush style=metallic\nKNOBS count=4\n')
        self.assertEqual(len(parts(m,'wheel')),2)
        m=generate('CONTROLLERTYPE controller=keyboard-synth\nKEYBED keys=49\nWHEELS pitch=1 mod=1\n')
        self.assertEqual(m['wheelPlacement'],'left-strip-vertical')

if __name__=='__main__':unittest.main(verbosity=2)
