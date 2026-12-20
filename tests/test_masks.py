import itertools
import unittest

import stromacount


class TestStromaCount(unittest.TestCase):
    def test_example(self):
        result = stromacount.analyze([
            [0, 1, 1, 2],
            [0, 1, 2, 2],
            [2, 2, 2, 1],
            [0, 0, 2, 2],
        ])
        self.assertEqual(result["background_pixels"], 4)
        self.assertEqual(result["tumor_pixels"], 4)
        self.assertEqual(result["stroma_pixels"], 8)
        self.assertAlmostEqual(result["tumor_percentage"], 100 / 3)
        self.assertAlmostEqual(result["stroma_percentage"], 200 / 3)

    def test_background_only(self):
        result = stromacount.analyze([[0, 0]])
        self.assertEqual(result["background_pixels"], 2)
        self.assertIsNone(result["tumor_percentage"])
        self.assertIsNone(result["stroma_percentage"])

    def test_every_2_by_3_mask(self):
        # Üç etiket ve altı piksel için olası 729 dizilişin tamamı.
        for pixels in itertools.product((0, 1, 2), repeat=6):
            tumor, stroma = pixels.count(1), pixels.count(2)
            tissue = tumor + stroma
            expected = {
                "tumor_pixels": tumor,
                "stroma_pixels": stroma,
                "background_pixels": pixels.count(0),
                "excluded_pixels": 0,
                "tumor_percentage": 100 * tumor / tissue if tissue else None,
                "stroma_percentage": 100 * stroma / tissue if tissue else None,
            }
            rows = [pixels[:3], pixels[3:]]
            for kind in (list, tuple, bytes):
                self.assertEqual(stromacount.analyze(map(kind, rows)), expected)

    def test_stream_weights_by_tissue_area(self):
        # Satır yüzdelerinin ortalaması %50 olurdu. Dört dokunun üçü stroma.
        rows = iter([[1, 0, 0], [2, 2, 2]])
        self.assertEqual(stromacount.analyze(rows)["stroma_percentage"], 75.0)

    def test_invalid_dimensions(self):
        for mask in ([], [[]], [[1], []], [[0, 2], [1]]):
            with self.subTest(mask=mask), self.assertRaises(ValueError):
                stromacount.analyze(mask)

    def test_invalid_labels_report_position(self):
        for label in (-1, 3, 255, 10**100):
            with self.subTest(label=label), self.assertRaisesRegex(ValueError, r"\[1\]\[1\]"):
                stromacount.analyze([[0, 1], [2, label]])
        with self.assertRaises(ValueError):
            stromacount.analyze([bytes([0, 255])])

    def test_invalid_types(self):
        for mask in (None, [1, 2], ["12"], [[1.0]], [[True]], [["1"]], [[None]]):
            with self.subTest(mask=mask), self.assertRaises(TypeError):
                stromacount.analyze(mask)

    def test_interrupted_stream_never_returns_partial_results(self):
        def rows():
            yield [0, 1, 2]
            raise OSError("interrupted")

        with self.assertRaisesRegex(OSError, "interrupted"):
            stromacount.analyze(rows())

    def test_original_labels_and_exclusion(self):
        mask = [[9, 6, 7, 1], [6, 6, 7, 8]]
        expected = dict(tumor_pixels=1, stroma_pixels=3, background_pixels=2,
                        excluded_pixels=2, tumor_percentage=25, stroma_percentage=75)
        for rows in (mask, map(bytes, mask), memoryview(bytes(sum(mask, []))).cast("B", (2, 4))):
            self.assertEqual(stromacount.analyze(rows, tumor=9, stroma=6,
                                                 background=7, exclude=(1, 8)), expected)

    def test_invalid_configuration(self):
        for options in (dict(tumor=2), dict(exclude=(0,)), dict(exclude=(7, 7)),
                        dict(background=-1), dict(stroma=256), dict(tumor=10**100)):
            with self.subTest(options=options), self.assertRaises(ValueError):
                stromacount.analyze([[0]], **options)
        for options in (dict(stroma=True), dict(exclude="3"), dict(exclude=[4.0])):
            with self.subTest(options=options), self.assertRaises(TypeError):
                stromacount.analyze([[0]], **options)

    def test_block_boundaries(self):
        for n in (1, 15, 16, 17, 31, 32, 33, 257):
            for pos in range(n):
                data = bytearray([2] * n)
                data[pos] = 1
                mask = memoryview(data).cast("B", (1, n))
                self.assertEqual(stromacount.analyze(mask), stromacount.analyze([list(data)]))
                data[pos] = 255
                with self.assertRaisesRegex(ValueError, "255"):
                    stromacount.analyze(mask)
            same = bytes([2] * n)
            self.assertEqual(stromacount.analyze([same])["stroma_pixels"], n)

    def test_buffer_shape_and_type(self):
        import array
        for x in (b"123", memoryview(bytes(8)).cast("B", (2, 2, 2)),
                  memoryview(array.array("h", [0, 1, 2]))):
            with self.assertRaises(TypeError):
                stromacount.analyze(x)

    def test_excluded_only_and_high_labels(self):
        m = memoryview(bytes([254, 255] * 17)).cast("B", (2, 17))
        result = stromacount.analyze(m, exclude=[254, 255])
        self.assertEqual(result["excluded_pixels"], 34)
        self.assertIsNone(result["stroma_percentage"])
        self.assertEqual(stromacount.analyze(m, tumor=254, stroma=255)["tumor_pixels"], 17)

    def test_unknown_in_uniform_block_releases_buffer(self):
        data = bytearray([15] * 32)
        with self.assertRaisesRegex(ValueError, "15"):
            stromacount.analyze(memoryview(data).cast("B", (2, 16)))
        data.append(0)




class TestRegion(unittest.TestCase):
    def test_all_small_regions(self):
        # 512 farklı tümör düzeni × dört yarıçap. Doğrudan her nokta çiftini dene.
        coords = list(itertools.product(range(3), repeat=2))
        for flags in itertools.product((1, 2), repeat=9):
            rows = [flags[i:i+3] for i in (0, 3, 6)]
            seeds = [p for p, value in zip(coords, flags) if value == 1]
            for radius in range(4):
                truth = bytes(any((x-i)**2+(y-j)**2 <= radius**2 for i,j in seeds)
                              for x,y in coords)
                area = stromacount.tumor_roi(rows, radius)
                self.assertEqual(area.tobytes(), truth)
                counted = stromacount.analyze(rows, roi=area)
                self.assertEqual(counted["tumor_pixels"], len(seeds))
                self.assertEqual(counted["stroma_pixels"], sum(truth)-len(seeds))
                self.assertEqual(counted["outside_roi_pixels"], 9-sum(truth))

    def test_radius_edge_and_empty(self):
        rows = [bytes([9]+[6]*5)] + [bytes([6]*6)]*5
        r = stromacount.tumor_roi(rows, radius_px=5, tumor=9)
        self.assertEqual((r.shape, r.format, r.readonly), ((6,6), "B", True))
        self.assertEqual((r[3,4], r[4,3], r[4,4], r[5,1]), (1,1,0,0))
        self.assertEqual(stromacount.tumor_roi([[1]], 0)[0,0], 1)
        self.assertEqual(stromacount.tumor_roi([[2]], 100)[0,0], 0)
        self.assertEqual(stromacount.tumor_roi(rows, 2**31-1, tumor=9).tobytes(), bytes([1]*36))
        empty = stromacount.analyze(rows, roi=stromacount.tumor_roi(rows, 4), tumor=9, stroma=6)
        self.assertEqual(empty["roi_pixels"], 0)
        self.assertIsNone(empty["stroma_percentage"])
        self.assertIsNone(empty["tumor_percentage"])

    def test_manual_roi(self):
        rows = [[1,2,3],[2,0,250]]
        r = [[255,True,1],[False,1,0]]
        self.assertEqual(stromacount.analyze(rows, exclude=(3,), roi=r),
                         dict(tumor_pixels=1, stroma_pixels=1, background_pixels=1, excluded_pixels=1,
                              tumor_percentage=50, stroma_percentage=50, roi_pixels=4, outside_roi_pixels=2))
        with self.assertRaises(ValueError):
            stromacount.analyze(rows, exclude=(3,), roi=[[1]*3]*2)
        self.assertEqual(stromacount.analyze([[1]], roi=None), stromacount.analyze([[1]]))

    def test_reject_bad_input(self):
        for radius in (True, 1.5, None, "50"):
            with self.assertRaises(TypeError):
                stromacount.tumor_roi([[1]], radius)
        for radius in (-1, 2**31, 10**99):
            with self.assertRaises(ValueError):
                stromacount.tumor_roi([[1]], radius)
        for bad in ([], [[]], [[1,2],[0]], [[-1]], [[256]], [[10**100]]):
            with self.assertRaises(ValueError):
                stromacount.tumor_roi(bad, 2)
        with self.assertRaises(TypeError):
            stromacount.tumor_roi([[True]], 0)
        with self.assertRaises(TypeError):
            stromacount.tumor_roi(iter([[1]]), 1)
        for r in ([], [[0,0]], [[2]], [[-1]], [[0],[1]]):
            with self.assertRaises(ValueError):
                stromacount.analyze([[1]], roi=r)
        with self.assertRaises(ValueError):
            stromacount.tumor_roi([[1]], 3, tumor=256)

    def test_block_boundaries_and_strides(self):
        for w in (1,15,16,17,31,32,33,64,111):
            data = bytes(i%3 for i in range(w*3))
            buf = memoryview(data).cast("B", (3,w))
            for flags in (bytes([1]*w+[255]*w+[0]*w),
                          bytes(i%2 for i in range(3*w))):
                r = memoryview(flags).cast("B", (3,w))
                out = stromacount.analyze(buf[::-1], roi=r[::-1])
                for label,key in enumerate(("background","tumor","stroma")):
                    self.assertEqual(out[key+"_pixels"], sum(p==label and bool(f)
                                                              for p,f in zip(data,flags)))
                self.assertEqual(stromacount.tumor_roi(buf[::-1], 1).tolist(),
                                 stromacount.tumor_roi(buf, 1).tolist()[::-1])
        for i in range(33):
            r = bytearray([1]*33)
            r[i] = 2
            with self.assertRaises(ValueError):
                stromacount.analyze([bytes(33)], roi=memoryview(r).cast("B", (1,33)))
            r.append(0)



if __name__ == "__main__":
    unittest.main()
