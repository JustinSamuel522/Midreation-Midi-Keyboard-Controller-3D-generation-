"""Phase 3: optional raised/hinged synth panel without breaking flat keyboards."""
import json
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ENGINE = ROOT / "build" / "midi_generator"


def generate(spec):
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        src = folder / "input.board"
        src.write_text(spec, encoding="utf8")
        proc = subprocess.run([str(ENGINE), str(src), str(folder), "7", "1"],
                              capture_output=True, text=True, timeout=40)
        if proc.returncode:
            raise AssertionError(proc.stderr)
        model = json.loads((folder / "design_1.json").read_text())
        obj = (folder / "design_1.obj").read_text()
        return model, obj


def coords(obj):
    return [tuple(map(float, line.split()[1:4])) for line in obj.splitlines()
            if line.startswith("v ")]


def body_relative_parts(model, predicate):
    return [(p["type"], round(p["x"], 3), round(p["z"]-model["depth"], 3),
             p["w"], p["d"], p["h"])
            for p in model["parts"] if predicate(p["type"])]


class HingedSynthPanelTests(unittest.TestCase):
    BASE = ("CONTROLLERTYPE controller=keyboard-synth\n"
            "KEYBED keys=61 type=semi-weighted\n"
            "KNOBS count=4 zone=center\n"
            "BUTTONS regular=4 zone=top\n")

    def test_opt_in_and_flat_default(self):
        flat, original = generate(self.BASE)
        explicit, obj = generate(self.BASE + "STYLE synth_panel=flat panel_angle=30\n")
        self.assertEqual(original, obj)
        self.assertEqual(flat["synthPanel"], "flat")
        self.assertEqual(explicit["synthPanel"], "flat")
        self.assertEqual(flat["parts"], explicit["parts"])

    def test_hinged_panel_inclines_controls_not_keys(self):
        flat, plain = generate(self.BASE)
        raised, obj = generate(self.BASE + "STYLE synth_panel=hinged panel_angle=30\n")
        self.assertEqual(raised["synthPanel"], "hinged")
        self.assertEqual(raised["panelAngle"], 30)
        # A panel rotated around its hinge keeps the same surface area.
        self.assertEqual(raised["depth"], flat["depth"])
        self.assertEqual(raised["parts"], flat["parts"])
        self.assertGreater(raised["triangles"], flat["triangles"])
        self.assertGreater(max(y for x,y,z in coords(obj)),
                           max(y for x,y,z in coords(plain)) + 8.)

    def test_steeper_angle_changes_actual_mesh(self):
        a, mesh_a = generate(self.BASE+"STYLE synth_panel=hinged panel_angle=18\n")
        b, mesh_b = generate(self.BASE+"STYLE synth_panel=hinged panel_angle=50\n")
        self.assertEqual([p["type"] for p in a["parts"]],
                         [p["type"] for p in b["parts"]])
        self.assertNotEqual(mesh_a, mesh_b)

    def test_wheel_housing_is_not_moved(self):
        flat, _ = generate(self.BASE + "WHEELS pitch=1 mod=1\n")
        hinged, _ = generate(self.BASE + "WHEELS pitch=1 mod=1\nSTYLE synth_panel=hinged\n")
        self.assertEqual(body_relative_parts(flat, lambda typ:typ=="wheel"),
                         body_relative_parts(hinged, lambda typ:typ=="wheel"))
        self.assertEqual(body_relative_parts(flat, lambda typ:typ.endswith("_key")),
                         body_relative_parts(hinged, lambda typ:typ.endswith("_key")))

    def test_invalid_options_and_non_keyboard_rejected(self):
        bad = ["CONTROLLERTYPE controller=board\nSTYLE synth_panel=hinged\n",
               self.BASE+"STYLE synth_panel=hinged panel_angle=90\n",
               self.BASE+"STYLE synth_panel=unsupported\n"]
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            for i, text in enumerate(bad):
                src=folder/f"bad_{i}.board"
                src.write_text(text,encoding="utf8")
                p=subprocess.run([str(ENGINE),str(src),str(folder),"7","1"],
                                 capture_output=True,text=True,timeout=30)
                self.assertNotEqual(p.returncode,0)

    def test_studio_exposes_keyboard_option(self):
        html = (ROOT / "studio" / "index.html").read_text()
        self.assertIn('id="synthPanel"', html)
        self.assertIn('id="panelAngle"', html)
        self.assertIn('synth_panel=${', html)

if __name__ == "__main__":
    unittest.main(verbosity=2)
