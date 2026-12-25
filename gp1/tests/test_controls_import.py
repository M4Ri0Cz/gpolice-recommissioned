import json
from pathlib import Path
import sys
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from import_mod_controls import extract,install,ACTIONS

class ControlsImport(unittest.TestCase):
    def test_saved_cfg_precedence_and_narrow_once(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t);mod=root/'mod';mod.mkdir();data=root/'data';data.mkdir();save=root/'save';save.mkdir()
            original=(ROOT/'config/native-default.cfg').read_bytes()
            (mod/'GPolice.cfg').write_bytes(original.replace(b'KEY_UP',b'KEY_DOWN').replace(b'KEY_LEFT',b'KEY_A'))
            (mod/'GPoliceMod.ini').write_text('[Controls]\nApplyKeyboard=false\n[Keyboard]\nLeft=KEY_B\n[Mouse]\nEnabled=true\nSensitivityX=900\n[MouseBindings]\nFire=1\nScan=1\n[Strafe]\nEnabled=true\nLeft=KEY_Q\nRight=KEY_E\n')
            p=extract(mod);self.assertEqual(p['keyboard']['Left'],'KEY_A');self.assertEqual(p['mouse']['SensitivityX'],100)
            self.assertEqual(p['mouse_bindings'][8],0)
            profile=root/'profile.json';profile.write_text(json.dumps(p))
            custom=original.replace(b'FX_Vol                 = 5',b'FX_Vol                 = 2')
            (save/'gpolice.cfg').write_bytes(custom);(save/'progress.sav').write_bytes(b'my progress')
            install(profile,data,save);after=(save/'gpolice.cfg').read_bytes()
            self.assertEqual(after.split(b'[Joystick Controls]')[1],custom.split(b'[Joystick Controls]')[1])
            self.assertEqual((save/'progress.sav').read_bytes(),b'my progress')
            self.assertEqual((save/'.native-controls-before.cfg').read_bytes(),custom)
            remapped=after.replace(b'KEY_A',b'KEY_D');(save/'gpolice.cfg').write_bytes(remapped)
            self.assertEqual(install(profile,data,save),{'already_imported':True})
            self.assertEqual((save/'gpolice.cfg').read_bytes(),remapped)
            self.assertEqual((mod/'GPolice.cfg').read_bytes(),original.replace(b'KEY_UP',b'KEY_DOWN').replace(b'KEY_LEFT',b'KEY_A'))
    def test_source_destination_and_symlink_rejected(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t);data=root/'data';data.mkdir();save=root/'save';save.mkdir()
            p={'version':1,'keyboard':dict.fromkeys(ACTIONS,'KEY_NONE'),'mouse':{},'mouse_bindings':[0]*16,'strafe':{'enabled':True,'left':'KEY_Q','right':'KEY_E'},'source_sha256':{}}
            profile=root/'profile.json';profile.write_text(json.dumps(p));outside=root/'outside';outside.write_bytes(b'unchanged')
            with self.assertRaises(ValueError):install(profile,data,data)
            (save/'GPOLICE.CFG').symlink_to(outside)
            with self.assertRaises(ValueError):install(profile,data,save)
            self.assertEqual(outside.read_bytes(),b'unchanged')
if __name__=='__main__':unittest.main()
