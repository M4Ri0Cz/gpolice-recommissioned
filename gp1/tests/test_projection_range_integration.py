import argparse,importlib.util,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('range_integration',ROOT/'scripts/integrate_projection_range.py')
m=importlib.util.module_from_spec(s);s.loader.exec_module(m)
EXE=None
class Integration(unittest.TestCase):
    def setUp(self):
        scratch=ROOT/'local/projection-range-tests';scratch.mkdir(parents=True,exist_ok=True)
        self.tmp=tempfile.TemporaryDirectory(prefix='case-',dir=scratch);self.root=Path(self.tmp.name)
        self.p=self.root/'recomp_0090.c'
        self.p.write_text('#include "recomp_types.h"\n'+'\n'.join(m.block(pc,a)*m.COUNTS[pc] for pc,a in m.SITES.items()))
    def tearDown(self):self.tmp.cleanup()
    def test_idempotent(self):
        before=self.p.read_bytes();self.assertEqual(m.integrate(EXE,self.root,True)['changed_files'],1)
        self.assertEqual(self.p.read_bytes(),before)
        self.assertEqual(m.integrate(EXE,self.root)['copies'],sum(m.COUNTS.values()))
        after=self.p.read_bytes();self.assertEqual(m.integrate(EXE,self.root)['changed_files'],0)
        self.assertEqual(self.p.read_bytes(),after)
    def test_missing_site_atomic(self):
        pc,a=next(iter(m.SITES.items()));self.p.write_text(self.p.read_text().replace(m.block(pc,a),''))
        before=self.p.read_bytes()
        with self.assertRaisesRegex(ValueError,'aliases'):m.integrate(EXE,self.root)
        self.assertEqual(self.p.read_bytes(),before)
    def test_duplicate_site_atomic(self):
        pc,a=next(iter(m.SITES.items()));self.p.write_text(self.p.read_text()+m.block(pc,a))
        before=self.p.read_bytes()
        with self.assertRaisesRegex(ValueError,'aliases'):m.integrate(EXE,self.root)
        self.assertEqual(self.p.read_bytes(),before)
    def test_missing_single_alias_atomic(self):
        pc='00487F14';a=m.SITES[pc]
        self.p.write_text(self.p.read_text().replace(m.block(pc,a),'',1))
        before=self.p.read_bytes()
        with self.assertRaisesRegex(ValueError,'aliases'):m.integrate(EXE,self.root)
        self.assertEqual(self.p.read_bytes(),before)
    def test_unknown_hook_atomic(self):
        self.p.write_text(self.p.read_text()+'\ngp_light_projection_unknown();')
        before=self.p.read_bytes()
        with self.assertRaisesRegex(ValueError,'Unknown'):m.integrate(EXE,self.root)
        self.assertEqual(self.p.read_bytes(),before)
    def test_wrong_oem_atomic(self):
        bad=self.root/'bad.exe';bad.write_bytes(b'wrong');before=self.p.read_bytes()
        with self.assertRaisesRegex(ValueError,'Unsupported'):m.integrate(bad,self.root)
        self.assertEqual(self.p.read_bytes(),before)
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--exe',type=Path,required=True);a,rest=p.parse_known_args();EXE=a.exe
    unittest.main(argv=[__file__]+rest)
