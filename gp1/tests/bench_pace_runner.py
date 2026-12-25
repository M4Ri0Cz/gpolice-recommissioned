"""No game, media or display needed for the pacing log contract."""
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import bench_shadows as bench


class PaceLog(unittest.TestCase):
    def test_confirmation(self):
        current = '[bench] wall-clock pace: 14 ms nominal gameplay interval (not for timing)'
        original = '[bench] wall-clock pace: each gameplay frame presented 14 ms after the previous one at the earliest'
        for value, log, step, valid in (
                ('14', current, True, True), ('014', original, True, True),
                ('14', current, False, False), ('14', '', True, False),
                ('7', current, True, False), ('bad', '', True, False)):
            with self.subTest(value=value, log=log, step=step):
                record = dict(environment={'GP_BENCH_PACE_MS': value}, problems=[],
                              fixed_step_active=step, pace_ms=bench.reported_pace(log))
                bench.check_pace(record)
                self.assertEqual(not record['problems'], valid)
                self.assertTrue(bench.paced(record))

    def test_summary_keeps_only_unpaced_flights(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            for label, fields in [
                    ('legacy', dict(environment={'GP_BENCH_PACE_MS': '50'})),
                    ('confirmed', dict(pace_ms=14)),
                    ('fixed', dict(environment={'GP_BENCH_STEP_MS': '7'}, pace_ms=0)),
                    ('ordinary', {})]:
                record = dict(label=label, bits='64', mode='off', binary='test',
                              binary_sha256='fixture', sections={}, **fields)
                (base / label).mkdir()
                (base / label / 'result.json').write_text(json.dumps(record))
            bench.summary(base)
            saved = json.loads((base / 'summary.json').read_text())
            self.assertEqual([r[0] for r in saved['builds']], ['fixed', 'ordinary'])


if __name__ == '__main__':
    unittest.main()
