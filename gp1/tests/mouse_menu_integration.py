import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from integrate_mouse_menu import integrate,hooks,CALLBACKS,HEADER
class MouseMenuIntegration(unittest.TestCase):
    def check_hooks(self,report,source):
        self.assertEqual(sum(r['copies'] for r in report),75)
        # Check the actual selection and cursor guards independently of hooks().
        self.assertEqual(source.count(b'gp_menu_uses_gamepad()'),2)
        self.assertEqual(source.count(
            b'SET_LO8(ebx, gp_menu_uses_gamepad() ? 0 : LO8(edx)); /* 0x0042D00E:'),1)
        self.assertEqual(source.count(
            b'ecx = gp_menu_uses_gamepad() ? 0 : MEM32(0x5052E4); /* 0x0042CF73:'),1)

    def fixture(self,path):
        s=HEADER+'\n'.join((old+'\n')*count for old,new,count in hooks())
        for address,kind,returns in CALLBACKS:
            s+=f'\nvoid sub_00{address}(void) {{\n    RECOMP_ENTER(0x00{address}u);\n    RECOMP_REGS_LOCALS\n'
            for pc in returns:s+=f'    RECOMP_FLAGS_OUT(); esp += 4; RECOMP_RETURN(); /* 0x00{pc}: ret  */\n'
            s+='}\n'
        path.write_text(s);return s
    def test_complete_idempotent(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'recomp_fixture.c';self.fixture(p);report=integrate(Path(d));first=p.read_bytes()
            self.check_hooks(report,first)
            integrate(Path(d));self.assertEqual(first,p.read_bytes())
            self.assertEqual(first.count(b'gp_mouse_menu_controller_after()'),3)
            self.assertEqual(first.count(b'gp_mouse_menu_settings_after()'),1)
    def test_unknown_scope_or_alias_never_write(self):
        for damage in ('global','callback','header'):
            with tempfile.TemporaryDirectory() as d:
                p=Path(d)/'recomp_fixture.c';s=self.fixture(p)
                s=s.replace(hooks()[0][0],'UNKNOWN',1) if damage=='global' else s.replace('void sub_004321E0','void sub_UNKNOWN',1) if damage=='callback' else s.replace(HEADER,'UNKNOWN')
                p.write_text(s)
                with self.assertRaises(ValueError):integrate(Path(d))
                self.assertEqual(p.read_text(),s)
    def test_actual_lift_disposable_syntax_preservation(self):
        sources=[ROOT/'generated'/f'recomp_{i:04d}.c' for i in (27,29,30)]
        if not all(p.exists() for p in sources):self.skipTest('Existing generated lift unavailable')
        before={p:hashlib.sha256(p.read_bytes()).hexdigest() for p in sources}
        with tempfile.TemporaryDirectory() as d:
            temp=Path(d);generated=temp/'generated';generated.mkdir();(temp/'src').symlink_to(ROOT/'src',target_is_directory=True)
            for p in sources:shutil.copyfile(p,generated/p.name)
            report=integrate(generated)
            self.check_hooks(report,(generated/'recomp_0027.c').read_bytes())
            first={p.name:p.read_bytes() for p in generated.glob('*.c')};integrate(generated);self.assertEqual(first,{p.name:p.read_bytes() for p in generated.glob('*.c')})
            if shutil.which('cc'):subprocess.run(['cc','-std=c11','-fsyntax-only','-DRECOMP_X87_EXTENDED=1','-Werror=implicit-function-declaration','-Wno-overflow',
                '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),'-include',str(ROOT/'generated/recomp_funcs.h')]+[str(p) for p in generated.glob('*.c')],check=True)
        self.assertEqual(before,{p:hashlib.sha256(p.read_bytes()).hexdigest() for p in sources})
if __name__=='__main__':unittest.main()
