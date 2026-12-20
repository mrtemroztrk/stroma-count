"""Run the small mask examples in the public documentation."""
import unittest
from stromacount import analyze, tumor_roi

class Guide(unittest.TestCase):
    def test_readme(self):
        mask = [[0,1,1],[2,2,2]]
        self.assertEqual(analyze(mask)['stroma_percentage'],60.)
        roi=tumor_roi(mask, radius_px=1)
        self.assertEqual(analyze(mask,roi=roi)['stroma_pixels'],2)

    def test_custom_labels(self):
        mask = [[0,7,7,0],[3,3,3,9],[3,0,0,0]]
        labels=dict(tumor=7,stroma=3,background=0,exclude=[9])
        whole=analyze(mask,**labels)
        self.assertEqual((whole['tumor_pixels'],whole['stroma_pixels']),(2,4))
        roi=tumor_roi(mask,radius_px=1,tumor=7)
        result=analyze(mask,roi=roi,**labels)
        self.assertEqual((result['stroma_pixels'],result['stroma_percentage']),(2,50.))
