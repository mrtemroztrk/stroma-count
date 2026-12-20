"""Generate small, lossless fixtures using only the Python standard library."""
import base64
import gzip
import json
from pathlib import Path
from struct import pack
from tempfile import TemporaryDirectory
import unittest
import zlib

from stromacount import create_dots

W, H = 64, 48
RGB = bytes(v for y in range(H) for x in range(W)
            for v in (190+x%31, 81+y%42, 136+(x+y)%62))
PPM = b'P6\n# sample\n64 48\n255\n' + RGB

def png(pixels=RGB, alpha=False, mpp=False):
    def chunk(k, v):
        return pack('>I', len(v)) + k + v + pack('>I', zlib.crc32(k+v))
    row = W*(4 if alpha else 3)
    content = b''.join(b'\0'+pixels[y:y+row] for y in range(0,len(pixels),row))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', pack('>IIBBBBB', W,H,8,6 if alpha else 2,0,0,0))
            + (chunk(b'pHYs',pack('>IIB',400000,400000,1)) if mpp else b'')
            + chunk(b'IDAT', zlib.compress(content)) + chunk(b'IEND',b''))

def tiff(tiled=False, compressed=False, big=False, endian='<'):
    # One strip or four tiles, with independent offsets and byte counts.
    def p(fmt, *x):return pack(endian+fmt,*x)
    a,b,addr = ('Q','Q',16) if big else ('H','I',8)
    header = (b'II' if endian=='<' else b'MM') + (p('HHHQ',43,8,0,16) if big else p('HI',42,8))
    tw,th = (W//2,H//2) if tiled else (W,H)
    blocks = []
    for y in range(0,H,th):
        for x in range(0,W,tw):
            pixels = b''.join(RGB[3*(j*W+x):3*(j*W+x+tw)] for j in range(y,y+th))
            blocks.append(zlib.compress(pixels) if compressed else pixels)
    tags = {256:W,257:H,258:(8,8,8),259:8 if compressed else 1,262:2,277:3,
            (325 if tiled else 279):tuple(map(len,blocks)),284:1}
    tags.update({322:tw,323:th} if tiled else {278:th})
    head_size = addr + (8 if big else 2) + (len(tags)+1)*(20 if big else 12) + (8 if big else 4)
    def directory(pos):
        tags[324 if tiled else 273] = tuple(pos+sum(map(len,blocks[:i])) for i in range(len(blocks)))
        extra = b''; result = p(a,len(tags))
        for key,val in sorted(tags.items()):
            vals = val if isinstance(val,tuple) else (val,)
            fmt,kind = ('H',3) if key in (258,259,262,277,284) else ('I',4)
            raw = p(fmt*len(vals),*vals)
            width = 8 if big else 4
            if len(raw)>width:
                raw,extra = p(b,head_size+len(extra)),extra+raw
            result += p('HH'+b,key,kind,len(vals))+raw.ljust(width,b'\0')
        return header+result+p(b,0)+extra
    return directory(len(directory(0)))+b''.join(blocks)

class Dots(unittest.TestCase):
    def setUp(self):
        t = TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.base = Path(t.name)
        self.src = self.base/'kimlik-örneği.bin'
        self.out = self.base/'çıktı'

    def run_file(self, raw, **options):
        self.src.write_bytes(raw)
        path = Path(create_dots(self.src,self.out,**options))
        self.assertEqual(path,self.out.with_suffix('.html'))
        text = path.read_text()
        self.assertNotIn(self.src.name,text)
        self.assertNotIn('https://',text)
        data = json.loads(text.split('const data=',1)[1].split(';\n',1)[0])
        self.assertFalse(data['reference'])
        return data

    def test_identical_pixels_spots(self):
        baseline = self.run_file(PPM)
        self.assertTrue(baseline['points'])
        for buf in (png(),gzip.compress(png()),tiff(),tiff(True,True),
                    tiff(True,False,True),tiff(False,True,True,'>'),tiff(True,False,False,'>')):
            with self.subTest(magic=buf[:8]):
                info = self.run_file(buf)
                self.assertEqual((info['w'],info['h']),(W,H))
                self.assertEqual(base64.b64decode(info['rgb']),RGB)
                self.assertEqual(info['points'],baseline['points'])
                for x,y,k,ref,score,adjust,reason,alt,detail in info['points']:
                    self.assertTrue(0<=x<W and 0<=y<H and k in (1,2) and ref==-1 and 0<=reason<18)
                    self.assertEqual(k==1,score>=adjust)
                    self.assertIn(detail,(0,1))
                    self.assertEqual(alt,-1)
                    if abs(score)<1.5:self.assertEqual(detail,1)

    def test_english_slide_workspace(self):
        self.run_file(PPM)
        html = self.out.with_suffix('.html').read_text()
        self.assertIn('<html lang="en">', html)
        self.assertIn('<aside id="panel"', html)
        self.assertLess(html.index('id="types"'),html.index('</aside>'))
        self.assertIn('id="point" hidden',html)
        self.assertIn('Tissue layers',html)
        self.assertIn('Screened only',html)
        self.assertIn('Needs review only',html)
        for removed in ('Blood vessel','Duct-like','Acinar tissue','Inflammation','<footer', 'id="info"', 'id="hint"', 'tr-TR', 'Scale unavailable in Turkish', 'Click a dot to inspect'):
            self.assertNotIn(removed,html)

    def test_background(self):
        info = self.run_file(png(b'\0'*(4*W*H),alpha=True))
        self.assertEqual(info['points'],[])
        self.assertEqual(base64.b64decode(info['rgb']),b'\xff'*(3*W*H))

    def test_scale(self):
        self.assertEqual(self.run_file(png(mpp=True))['mpp'],2.5)
        self.assertEqual(self.run_file(png(mpp=True),mpp=3.)['mpp'],3.)
        self.assertEqual(self.run_file(PPM,mpp=1.5)['w'],W//2)
        self.assertGreater(len(self.run_file(PPM,spacing=8)['points']),len(self.run_file(PPM)['points']))

    def test_protect_input_and_existing_report(self):
        self.src.write_bytes(PPM)
        dst = self.base/'var.HTML'
        self.assertEqual(create_dots(str(self.src),dst),str(dst))
        with self.assertRaises(ValueError):create_dots(dst,dst)
        prev = dst.read_bytes()
        for data in (b'broken',png()[:-5],tiff()[:-1],b'II*\0'+b'\xff'*32,b'\xff\xd8\xff\xc0'+b'\0'*20,
                     b'P6\n99999 99999\n255\nabc',b'BM'+b'\0'*80):
            self.src.write_bytes(data)
            with self.assertRaises(ValueError):create_dots(self.src,dst)
            self.assertEqual(prev,dst.read_bytes())
        self.assertFalse(list(self.base.glob('*.tmp.*')))

    def test_invalid_options(self):
        self.src.write_bytes(PPM)
        for options in (dict(level=1),dict(level=200),dict(spacing=1),dict(mpp=-1),dict(mpp=float('nan'))):
            with self.assertRaises(ValueError):create_dots(self.src,self.out,**options)
        with self.assertRaises(FileNotFoundError):create_dots(self.base/'absent',self.out)
        with self.assertRaises(OSError):create_dots(self.src,self.base/'not-created'/'file')
        with self.assertRaises(ValueError):create_dots(self.src,'')
        with self.assertRaises(ValueError):create_dots(self.src,'a\0b')
