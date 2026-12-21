# StromaCount

StromaCount is a small C extension for Python that helps researchers inspect **tumor and stroma candidates** in pancreatic H&E sections. It can also count pixels in an existing segmentation mask. It runs locally and has no third-party runtime dependencies.

## Run your first example

Choose a guide and run the commands in order. Each starts in a terminal, installs [StromaCount from PyPI](https://pypi.org/project/stromacount/) in a private Python environment and opens a real pancreatic cancer section in your browser. You do not need a GitHub checkout or your own image.

| System | Start here |
| --- | --- |
| Linux | [Terminal, including servers and SSH](https://github.com/mrtemroztrk/stroma-count/blob/main/docs/linux.md) |
| Windows | [PowerShell](https://github.com/mrtemroztrk/stroma-count/blob/main/docs/windows.md) |
| macOS | [Terminal on Apple silicon and Intel](https://github.com/mrtemroztrk/stroma-count/blob/main/docs/macos.md) |

The [ST11588 example](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSM9331990) produces an offline report with 653 candidate dots in version 0.6.1. The [walkthrough](https://github.com/mrtemroztrk/stroma-count/blob/main/docs/usage.md#check-the-example-report) explains what to look for and how to switch to your own image.

## Install in an existing Python environment

```bash
python -m pip install stromacount
```

Use CPython 3.10 or newer. If pip builds from source, you need a C11 compiler and Python development headers.

## Inspect a section

```python
from stromacount import create_dots

report = create_dots("section.tiff", "review")
print(report)  # review.html
```

Open **review.html** in a browser. Green dots mark stroma candidates and red dots mark tumor candidates. Toggle each layer in the left panel, zoom in, or click a dot to see what influenced the prediction. Hollow dots need closer review.

The report works offline and contains a copy of the image. Check for identifying information before sharing it.

Use an RGB TIFF, BigTIFF, PNG, JPEG, BMP or PPM file. Some pyramidal SVS files are supported. If the image lacks scale metadata, supply the known micrometers per pixel, for example `create_dots("section.png", "review", mpp=0.5)`.

## How it works

StromaCount samples small circles on a grid, skips blank areas and compares color, texture and light spaces with nearby tissue. Simple threshold rules combine those measurements into a score for each dot. A second check flags uncertain calls for review.

The score is not a probability. The two-class model can mistake normal pancreas and inflammation for tumor. Use it for exploratory research in regions already selected for tumor and stroma. It has not been validated for clinical diagnosis.

## Count an existing mask

If you already have labeled pixels, use `analyze` to measure areas directly. By default, 0 means background, 1 means tumor and 2 means stroma.

```python
from stromacount import analyze, tumor_roi

mask = [[0, 1, 1],
        [2, 2, 2]]

print(analyze(mask)["stroma_percentage"])  # 60.0
region = tumor_roi(mask, radius_px=1)
print(analyze(mask, roi=region)["stroma_pixels"])  # 2
```

The percentage uses only tumor and stroma pixels. The optional region includes tumor pixels and their surroundings within the specified radius.

## Open-data benchmark

In a seven-section comparison using [Peng et al.](https://doi.org/10.1016/j.xcrm.2026.102611) and [GEO GSE311783](https://www.ncbi.nlm.nih.gov/geo/query/acc.cgi?acc=GSE311783), 4,555 of 5,401 tumor or stroma spots agreed with the digitized pathologist labels (84.34%). Including other tissue types reduced tumor precision to 36.13%. These are development results.

[Kim et al.](https://doi.org/10.3389/fonc.2024.1346237) and [Moncada et al.](https://doi.org/10.1038/s41587-019-0392-8) provided separate regional comparisons. See the [benchmark methods, original datasets and citations](https://github.com/mrtemroztrk/stroma-count/blob/main/docs/benchmark.md) for the selection criteria, exclusions and per-study results. The source distribution also includes the guide, aggregate counts and recalculation script.

[Usage guide and build instructions](https://github.com/mrtemroztrk/stroma-count/blob/main/docs/usage.md)
