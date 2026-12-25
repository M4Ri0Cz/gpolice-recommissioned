from pathlib import Path
import json,sys,tempfile,unittest
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'scripts'))
import import_mod_settings as migration
class Settings(unittest.TestCase):
    def test_profile_migration_preserves_user_keys_and_progression(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);cfg=p/'GPOLICE.CFG';data=(ROOT/'config/native-default.cfg').read_bytes()
            data=data.replace(b'Kb_Fire                = KEY_L_CTRL',b'Kb_Fire                = KEY_B').replace(b'Music_Vol              = 5',b'Music_Vol              = 2')
            cfg.write_bytes(data);(p/'gpolice.sav').write_bytes(b'campaign-progress')
            report=migration.install(ROOT/'config/mod-settings.json',p)
            fields=migration.fields(cfg.read_bytes())
            self.assertEqual(fields['GFX1_ViewDepth'],'V_FAR');self.assertEqual(fields['GFX1_TrafficDensity'],'HIGH')
            self.assertEqual(fields['GFX1_Resolution'],'640x480');self.assertEqual(fields['GFX3_ViewDepth'],'MID')
            self.assertEqual(fields['Kb_Fire'],'KEY_B');self.assertEqual(fields['Music_Vol'],'2')
            self.assertEqual((p/'gpolice.sav').read_bytes(),b'campaign-progress')
            self.assertEqual((p/'.native-settings-before.cfg').read_bytes(),data)
            self.assertIn('Music_Vol',report['preserved_native_edits'])
            edited=cfg.read_bytes().replace(b'GFX1_ViewDepth         = V_FAR',b'GFX1_ViewDepth         = NEAR');cfg.write_bytes(edited)
            self.assertEqual(migration.install(ROOT/'config/mod-settings.json',p),{'already_imported':True});self.assertEqual(cfg.read_bytes(),edited)
    def test_symlink_and_incomplete_migration_are_nonmutating(self):
        for kind in ('alias','duplicate','missing','partial'):
            with tempfile.TemporaryDirectory() as d:
                p=Path(d);cfg=p/'GPOLICE.CFG';data=(ROOT/'config/native-default.cfg').read_bytes();cfg.write_bytes(data)
                if kind=='alias':cfg.unlink();cfg.symlink_to(ROOT/'config/native-default.cfg')
                elif kind=='duplicate':cfg.write_bytes(data+b'GFX1_ViewDepth = MID\n')
                elif kind=='missing':cfg.write_bytes(data.replace(b'GFX1_ViewDepth',b'UnknownDepth'))
                else:(p/'.native-settings-before.cfg').write_bytes(b'prior-recovery')
                original={x.name:x.read_bytes() for x in p.iterdir()}
                with self.assertRaises(ValueError):migration.install(ROOT/'config/mod-settings.json',p)
                self.assertEqual(original,{x.name:x.read_bytes() for x in p.iterdir()})
if __name__=='__main__':unittest.main()
