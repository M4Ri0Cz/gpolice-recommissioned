import importlib.util,unittest
from pathlib import Path
from unittest.mock import patch
from PIL import Image,ImageDraw
s=importlib.util.spec_from_file_location('detector',Path(__file__).resolve().parents[1]/'scripts/detect_light_streaks.py')
m=importlib.util.module_from_spec(s);s.loader.exec_module(m)
class Detector(unittest.TestCase):
    def test_inactive_probe_is_not_a_pass(self):
        with patch.object(Path,'read_text',return_value='normal runtime log'):
            with self.assertRaisesRegex(ValueError,'active'):m.analyze('unused.log','unused')
    def test_horizontal_and_vertical(self):
        for box in [(10,50,180,51),(50,10,51,180)]:
            im=Image.new('RGB',(200,200));ImageDraw.Draw(im).rectangle(box,fill=(10,40,120))
            self.assertTrue(m.visible_run(im,box)['visible_candidate'])
    def test_occlusion_still_detects_visible_segment(self):
        im=Image.new('RGB',(200,200));d=ImageDraw.Draw(im);d.line((10,50,180,50),fill=(0,70,100));d.rectangle((70,45,120,55),fill=(0,0,0))
        self.assertTrue(m.visible_run(im,(10,50,180,50))['visible_candidate'])
    def test_thick_glow_is_not_line(self):
        im=Image.new('RGB',(200,200));ImageDraw.Draw(im).rectangle((5,40,190,60),fill=(0,70,100))
        self.assertFalse(m.visible_run(im,(10,50,180,50))['visible_candidate'])
    def test_no_colour_or_no_contrast(self):
        for colour in [(0,0,0),(255,255,255)]:
            im=Image.new('RGB',(200,200));ImageDraw.Draw(im).line((10,50,180,50),fill=colour)
            self.assertFalse(m.visible_run(im,(10,50,180,50))['visible_candidate'])
    def test_border_and_offscreen_are_safe(self):
        im=Image.new('RGB',(200,200))
        for b in [(-50,-10,250,0),(199,0,200,200),(0,198,200,199),(400,500,700,501)]:
            self.assertFalse(m.visible_run(im,b)['visible_candidate'])
if __name__=='__main__':unittest.main()
