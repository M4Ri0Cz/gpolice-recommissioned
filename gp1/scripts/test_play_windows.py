"""Source-launch profile/environment contracts; synthetic inputs, no game or audio."""
import configparser,os,sys,tempfile
from pathlib import Path
from unittest import TestCase,main,mock
import play_windows as play

class LaunchContracts(TestCase):
    def setUp(self):
        base=play.ROOT/'local/windows-tests';base.mkdir(parents=True,exist_ok=True)
        self.tmp=tempfile.TemporaryDirectory(dir=base);self.addCleanup(self.tmp.cleanup);self.root=Path(self.tmp.name)
        (self.root/'config').mkdir();(self.root/'config/GPoliceNative.ini').write_text('[Native]\nConfigVersion=2\n[Demo]\nRecordHistory=true\n')
        (self.root/'config/native-default.cfg').write_text('private original defaults')
        self.profile=self.root/'profile'
        self.patch=mock.patch.object(play,'ROOT',self.root);self.patch.start();self.addCleanup(self.patch.stop)
    def run_launch(self):
        with mock.patch.object(sys,'argv',['play_windows','--profile',str(self.profile),'--build',str(self.root/'build'),'--check']),mock.patch.object(play.subprocess,'run',return_value=mock.Mock(returncode=0)) as run:
            self.assertEqual(play.main(),0);return run.call_args
    def test_new_profile_disables_unbounded_optional_recording(self):
        self.run_launch();c=configparser.ConfigParser();c.read(self.profile/'GPoliceNative.ini')
        for section,key in [('Demo','RecordHistory'),('Diagnostics','MemoryLog'),('Diagnostics','AttractLog'),('Audio','RemasteredSound')]:self.assertFalse(c.getboolean(section,key))
        self.assertEqual((self.profile/'overlay/GPOLICE.CFG').read_text(),'private original defaults')
    def test_existing_settings_and_save_preserved(self):
        self.run_launch();ini=self.profile/'GPoliceNative.ini';ini.write_bytes(b'preserve exact private settings\r\n')
        save=self.profile/'overlay/gpolice.sav';save.write_bytes(b'private save')
        self.run_launch();self.assertEqual(ini.read_bytes(),b'preserve exact private settings\r\n');self.assertEqual(save.read_bytes(),b'private save')
    def test_diagnostic_environment_removed(self):
        with mock.patch.dict(os.environ,{'GP_WINDOW_HIDDEN':'1','GP_AUTOPLAY':'1','SDL_AUDIODRIVER':'dummy','HLE_TEST':'1'}):args=self.run_launch()
        self.assertFalse(any(k.startswith(('GP_','HLE_','SDL_','RECOMP_')) for k in args.kwargs['env']))
        self.assertEqual(args.args[0][1],'--check-config')
    def test_second_launch_refuses_owned_profile_lock(self):
        self.run_launch();import msvcrt
        with (self.profile/'session.lock').open('r+b') as handle:
            msvcrt.locking(handle.fileno(),msvcrt.LK_NBLCK,1)
            try:
                with self.assertRaises(OSError):self.run_launch()
            finally:handle.seek(0);msvcrt.locking(handle.fileno(),msvcrt.LK_UNLCK,1)
if __name__=='__main__':main()
