"""Exercise the real generated units in scratch storage without disc access."""
from pathlib import Path
import re
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
import integrate_projection_range as guard


class ProjectionIntegration(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.corrected = {}
        cls.original = {}
        for unit in (86, 89, 90):
            name = f'recomp_{unit:04d}.c'
            text = (ROOT / 'generated' / name).read_text()
            cls.corrected[name] = text
            cls.original[name] = re.sub(
                r'gp_object_projection_safe\(_flag_a, MEM16\(0x53E05[CE]\)\)',
                'CMP_LE(_flag_a, _flag_b)', text.replace(guard.INCLUDE, ''))

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        for name, text in self.original.items():
            (self.root / name).write_text(text)

    def contents(self):
        return {p.name: p.read_text() for p in self.root.glob('*.c')}

    def test_clean_dry_run_apply_and_verify(self):
        report = guard.integrate(self.root, check=True)
        self.assertEqual(list(report['copies'].values()), [17, 18, 10, 11, 1, 1])
        self.assertEqual(report['changed_files'], 3)
        self.assertEqual(self.contents(), self.original)
        with self.assertRaises(ValueError):
            guard.integrate(self.root, require_applied=True)
        guard.integrate(self.root)
        self.assertEqual(self.contents(), self.corrected)
        self.assertEqual(guard.integrate(self.root)['changed_files'], 0)
        self.assertEqual(self.contents(), self.corrected)

    def test_reject_drift_before_writing(self):
        name = 'recomp_0090.c'
        for source, old, new in (
            (self.original, '0x0048F184:', '0x0048F185:'),
            (self.original, 'void sub_0048EEA4', 'void sub_0048EEA5'),
            (self.original, 'goto L_0048F1EF', 'goto L_0048F1A8'),
            (self.original, guard.HEADER, ''),
            (self.corrected, 'MEM16(0x53E05C))', 'MEM16(0x53E05E))'),
            (self.corrected, guard.INCLUDE, ''),
        ):
            with self.subTest(old=old):
                changed = source[name].replace(old, new, 1)
                self.assertNotEqual(changed, source[name])
                with self.assertRaises(ValueError):
                    guard.plan_unit(name, changed)
        (self.root / name).write_text(self.corrected[name])
        self.assert_rejected()
        (self.root / name).write_text(self.original[name])
        (self.root / 'recomp_0091.c').write_text('0x00632EA0u')
        self.assert_rejected()

    def assert_rejected(self):
        before = self.contents()
        with self.assertRaises(ValueError):
            guard.integrate(self.root)
        self.assertEqual(self.contents(), before)

    def test_interrupted_commit(self):
        replace = Path.replace

        def fail_second(path, target):
            if path.name == 'recomp_0089.c':
                raise OSError('simulated replacement failure')
            return replace(path, target)

        with patch.object(Path, 'replace', fail_second), self.assertRaises(OSError):
            guard.integrate(self.root)
        self.assertEqual(self.contents(), self.original)
        self.assert_rejected()


if __name__ == '__main__':
    unittest.main()
