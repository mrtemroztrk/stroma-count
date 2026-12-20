# StromaCount

StromaCount is a small C extension for Python that helps researchers inspect **tumor and stroma candidates** in pancreatic H&E sections. It can also count pixels in an existing segmentation mask. It runs locally and has no third-party runtime dependencies.

## Install

```bash
python -m pip install stromacount
```

Use CPython 3.10 or newer on Linux, macOS or Windows. If pip builds from source, you need a C11 compiler and Python development headers.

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

[Usage guide and build instructions](https://github.com/mrtemroztrk/stroma-count/blob/main/docs/usage.md)
