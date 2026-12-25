#!/usr/bin/env python3
"""Guard/alias tests using isolated generated-text fixtures and original reads."""
import argparse
import importlib.util
from pathlib import Path
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('world_integrator',ROOT/'scripts/integrate_world_options.py')
world=importlib.util.module_from_spec(spec);spec.loader.exec_module(world)
EXE=None

class Integration(unittest.TestCase):
    @classmethod
    def setUpClass(cls):cls.rows=world.replacements(EXE)
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(prefix='gpolice-world-')
        self.path=Path(self.temp.name)
        for i,(_,old,_,copies) in enumerate(self.rows):
            if copies:(self.path/f'recomp_{i:04d}.c').write_text('#include "recomp_types.h"\n'+('\n\n'.join([old]*copies))+'\n')
    def tearDown(self):self.temp.cleanup()
    def contents(self):return {p.name:p.read_bytes() for p in self.path.glob('*.c')}
    def test_check_is_read_only_then_repeat_is_idempotent(self):
        before=self.contents();checked=world.integrate(EXE,self.path,check=True)
        self.assertGreater(checked['changed_files'],0);self.assertEqual(before,self.contents())
        first=world.integrate(EXE,self.path);after=self.contents()
        self.assertEqual(world.integrate(EXE,self.path)['changed_files'],0);self.assertEqual(after,self.contents())
        self.assertEqual(sum(r['copies'] for r in first['hooks']),sum(row[3] for row in self.rows))
        self.assertEqual([r['address'] for r in first['hooks'] if not r['copies']],['0x0048dac4'])
    def test_missing_alias_leaves_all_files_unchanged(self):
        p=self.path/'recomp_0001.c';p.write_text(p.read_text().replace(self.rows[1][1],'',1));before=self.contents()
        with self.assertRaisesRegex(ValueError,'expected 7'):world.integrate(EXE,self.path)
        self.assertEqual(before,self.contents())
    def test_partial_edit_is_rejected_instead_of_nesting(self):
        world.integrate(EXE,self.path)
        p=self.path/'recomp_0003.c';p.write_text(p.read_text().replace('gp_product<0?16383:0','gp_product<0?16382:0'))
        before=self.contents()
        with self.assertRaisesRegex(ValueError,'partial'):world.integrate(EXE,self.path)
        self.assertEqual(before,self.contents())
    def test_missing_header_is_atomic(self):
        p=self.path/'recomp_0001.c';p.write_text(p.read_text().replace('#include "recomp_types.h"',''))
        before=self.contents()
        with self.assertRaisesRegex(ValueError,'header'):world.integrate(EXE,self.path)
        self.assertEqual(before,self.contents())
    def test_unrecognized_original_binary_rejected(self):
        bad=self.path/'wrong.exe';bad.write_bytes(b'wrong original');before=self.contents()
        with self.assertRaisesRegex(ValueError,'Unsupported'):world.integrate(bad,self.path)
        self.assertEqual(before,self.contents())
    def test_absent_ratio_does_not_silently_accept_new_coverage(self):
        row=next(row for row in self.rows if row[0]==0x48dac4)
        (self.path/'recomp_extra.c').write_text('#include "recomp_types.h"\n'+row[1]);before=self.contents()
        with self.assertRaisesRegex(ValueError,'expected 0'):world.integrate(EXE,self.path)
        self.assertEqual(before,self.contents())
    def test_original_branches_remain_present(self):
        world.integrate(EXE,self.path)
        for i,(_,old,new,copies) in enumerate(self.rows):
            if not copies:continue
            source=(self.path/f'recomp_{i:04d}.c').read_text()
            self.assertEqual(source.count(new),copies)
            if 'if (gp_world_extended())' in new:self.assertEqual(source.count(old),copies)

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--exe',type=Path,required=True)
    args,remaining=parser.parse_known_args();EXE=args.exe
    unittest.main(argv=[__file__]+remaining)
